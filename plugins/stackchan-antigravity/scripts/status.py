"""Local, advisory Antigravity lifecycle hook for M5Stack StackChan.

Maps Antigravity lifecycle hooks and tools 1-to-1 (mutually exclusive, zero overlap)
to the StackChan loopback bridge protocol (127.0.0.1:47653/event), auto-starts the
shared desktop bridge on demand if offline, and prints a valid Antigravity protojson
response on stdout. Never forwards prompts, paths, raw tool arguments, or secrets.
"""
import hashlib
import http.client
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

VALID_SOURCES = {'antigravity', 'dsh', 'codex'}
PLUGIN_ROOT = Path(__file__).resolve().parents[1]


def _bridge_script():
    """Resolve the shared bridge without depending on the author's checkout path."""
    configured = os.environ.get('STACKCHAN_BRIDGE_SCRIPT', '').strip()
    if configured:
        return Path(configured).expanduser()

    workspace = os.environ.get('STACKCHAN_WORKSPACE', '').strip()
    if workspace:
        return Path(workspace).expanduser() / 'bridge' / 'bridge.py'

    # This works when the plugin is run directly from a repository checkout.
    checkout = PLUGIN_ROOT.parents[1] / 'bridge' / 'bridge.py'
    if checkout.is_file():
        return checkout

    # Keep local development convenient when the current directory is the repo.
    return Path.cwd() / 'bridge' / 'bridge.py'

# Mutually exclusive shell command heuristics (display only; never executed or transmitted).
COMMANDS = {
    'coding': {
        'apply_patch', 'set-content', 'add-content', 'out-file', 'new-item',
        'copy-item', 'move-item', 'rename-item', 'mkdir', 'touch', 'tee',
    },
    'searching': {'rg', 'grep', 'find', 'findstr', 'select-string', 'fd', 'sls'},
    'reading': {
        'cat', 'ls', 'dir', 'head', 'tail', 'type', 'get-content', 'get-childitem',
        'get-item', 'get-command', 'get-location', 'get-process',
        'get-ciminstance', 'resolve-path', 'gc', 'gci', 'pwd', 'tree',
    },
}

CHECKING_CMDS = {'get-filehash', 'test-path', 'eslint', 'flake8', 'mypy', 'pyright', 'pylint', 'shellcheck'}
DEBUGGING_CMDS = {'gdb', 'lldb', 'pdb', 'esptool', 'windbg', 'strace'}
BUILDING_CMDS = {'make', 'arduino-cli', 'g++', 'gcc', 'clang', 'clang++', 'rustc', 'javac', 'msbuild'}

SHELL_TOOLS = {
    'run_command', 'bash', 'shell', 'shell_command', 'exec_command',
    'powershell', 'pwsh', 'terminal',
}

# 1-to-1 mutually exclusive tool sets (each maps to a distinct StackChan face).
WAITING_TOOLS = {'ask_question', 'ask_user_question', 'askuserquestion', 'request_user_input', 'notify_user'}
PLANNING_TOOLS = {'update_steps', 'update_focus', 'task_boundary', 'update_plan'}
WEBSEARCH_TOOLS = {'search_web', 'web_search', 'websearch', 'web_search_call', 'web_search_preview', 'search_marketplace'}
SEARCHING_TOOLS = {'grep_search', 'find_by_name', 'codebase_search', 'ripgrep'}
ANALYZING_TOOLS = {'view_file_outline', 'view_code_item', 'read_url_content', 'webfetch', 'web_fetch', 'open_page'}
READING_TOOLS = {'read_file', 'view_file', 'list_dir', 'read_terminal', 'command_status', 'list_plugin_accounts'}
CODING_TOOLS = {
    'edit_file', 'write_file', 'write_to_file', 'replace_file_content',
    'multi_replace_file_content', 'edit', 'multiedit', 'write',
    'apply_patch', 'applypatch', 'patch', 'notebookedit',
}
RUNNING_TOOLS = {'invoke_subagent', 'run_workflow', 'swarm', 'browser_subagent', 'send_command_input', 'manage_task'}
OTHER_TOOLS = {'schedule', 'define_subagent', 'manage_subagents', 'send_message'}

STOP_ERROR_REASONS = {
    'ERROR', 'MAX_INVOCATIONS', 'MAX_FORCED_INVOCATIONS',
    'MAX_TOKEN_BUDGET_EXCEEDED', 'TERMINAL_CUSTOM_HOOK',
}


def sanitize_label(label):
    if not isinstance(label, str):
        return ''
    cleaned = ''.join(ch for ch in label if 0x20 <= ord(ch) <= 0x7E).strip()
    return cleaned[:15]


def command_detail(args):
    if isinstance(args, dict):
        cmd = args.get('CommandLine') or args.get('command') or args.get('cmd')
    else:
        cmd = args
    if isinstance(cmd, list):
        cmd = ' '.join(x for x in cmd if isinstance(x, str))
    if not isinstance(cmd, str):
        return 'running', ''
    cmd = cmd[:16384].casefold().strip()
    unwrapped = re.sub(
        r'^.*?\b(?:pwsh|powershell|bash|sh|cmd)(?:\.exe)?["\']?\s+(?:-\w+\s+)*?(?:-command|-c|-lc|/c)\s+',
        '',
        cmd,
    )
    if cmd != unwrapped and len(unwrapped) > 1 and unwrapped[0] in ('"', "'") and unwrapped[-1] == unwrapped[0]:
        unwrapped = unwrapped[1:-1]
    cmd = re.sub(r"\"[^\"\n]*\"|'[^'\n]*'", ' VALUE ', unwrapped)

    phases = set()
    run_detail = ''
    read_detail = ''

    for part in re.split(r'[;\n|&{}]', cmd):
        part = re.sub(r'^\s*\$[\w:]+\s*=\s*', '', part).strip()
        words = part.split(None, 3)
        if not words:
            continue
        name = re.split(r'[/\\]', words[0])[-1].removesuffix('.exe')

        if re.search(r'\.(write_text|write_bytes)\s*\(', part):
            phases.add('coding')

        # 1. Debugging (highest specificity under running)
        if (name in DEBUGGING_CMDS
                or re.search(r'\b(?:-m\s+pdb|--inspect(?:-\w+)?|--debug)\b', part)):
            phases.add('running')
            run_detail = 'DEBUGGING'
        # 2. Testing
        elif name in ('pytest', 'ctest') or re.match(
            r'^(?:python[\d.]* (?:-m (?:pytest|unittest))|node --test|(?:npm|pnpm|yarn|cargo|go|dotnet) (?:run )?test)(?:\s|$)',
            part,
        ):
            phases.add('running')
            if run_detail != 'DEBUGGING':
                run_detail = 'TESTING'
        # 3. Building
        elif name in BUILDING_CMDS or re.match(
            r'^(?:cmake --build|(?:npm|pnpm|yarn|cargo|go|dotnet) (?:run )?build|\.?[/\\]?build(?:-[\w-]+)?\.ps1)(?:\s|$)',
            part,
        ):
            phases.add('running')
            if not run_detail:
                run_detail = 'BUILDING'

        # 4. Reviewing vs Checking vs Searching under git / linters
        if name == 'git' and len(words) > 1:
            if words[1] in ('diff', 'show'):
                phases.add('reading')
                read_detail = 'REVIEWING'
            elif words[1] in ('status', 'log', 'ls-files', 'branch'):
                phases.add('reading')
                if read_detail != 'REVIEWING':
                    read_detail = 'CHECKING'
            elif words[1] == 'grep':
                phases.add('searching')
        elif name in CHECKING_CMDS or re.match(r'^(?:ruff check|tsc --noemit|cargo check)(?:\s|$)', part):
            phases.add('reading')
            if read_detail != 'REVIEWING':
                read_detail = 'CHECKING'

        for phase, names in COMMANDS.items():
            if name in names:
                phases.add(phase)
        if name in ('pytest', 'ctest', 'npm', 'pnpm', 'cargo', 'node', 'dotnet', 'go', 'make', 'cmake') or name.startswith('python'):
            phases.add('running')

    phase = next((p for p in ('coding', 'running', 'searching', 'reading') if p in phases), 'running')
    if phase == 'running':
        return phase, run_detail
    if phase == 'reading':
        return phase, read_detail
    return phase, ''


def tool_detail(name, args):
    raw = name.casefold() if isinstance(name, str) else ''
    short = raw.split('__')[-1].split('.')[-1]

    if short in SHELL_TOOLS:
        return command_detail(args)
    if short in WAITING_TOOLS:
        return 'waiting', ''
    if short in PLANNING_TOOLS:
        return 'thinking', 'PLANNING'
    if short in WEBSEARCH_TOOLS:
        return 'searching', 'WEBSEARCHING'
    if short in SEARCHING_TOOLS:
        return 'searching', ''
    if short in ANALYZING_TOOLS:
        return 'reading', 'ANALYZING'
    if short in READING_TOOLS:
        return 'reading', ''
    if short in CODING_TOOLS:
        return 'coding', ''
    if 'devtools' in raw or re.search(r'(?:^|_)debug(?:_|$)', short):
        return 'running', 'DEBUGGING'
    if short in RUNNING_TOOLS:
        return 'running', ''
    if short in OTHER_TOOLS:
        return 'other', ''

    # Fallback heuristics for third-party / MCP tools
    if re.search(r'(?:^|_)(?:search|grep|glob|find|lookup)(?:_|$)', short):
        return 'searching', ''
    if re.search(r'(?:^|_)(?:edit|write|create|save|replace|patch|update)_(?:file|text|code|lines)(?:_|$)', short):
        return 'coding', ''
    if re.search(r'(?:^|_)(?:read|list|inspect|view|open|get_file|snapshot)(?:_|$)', short):
        return 'reading', ''
    if re.search(r'(?:^|_)(?:run|exec|test|terminal|repl)(?:_|$)', short):
        return 'running', ''
    return 'other', ''


def decode(payload):
    if not isinstance(payload, dict):
        return None
    event = payload.get('hookEventName')
    session = payload.get('conversationId')
    if not isinstance(event, str) or not isinstance(session, str) or not session:
        return None

    source = os.environ.get('STACKCHAN_SOURCE', 'antigravity').strip().lower()
    if source not in VALID_SOURCES:
        source = 'antigravity'

    state = None
    label = ''

    if event in ('SessionStart', 'PreInvocation', 'PostInvocation', 'PostToolUse'):
        state = 'thinking'
    elif event == 'PreToolUse':
        tool_call = payload.get('toolCall') or {}
        if isinstance(tool_call, dict):
            state, label = tool_detail(tool_call.get('name'), tool_call.get('args'))
        else:
            state = 'other'
    elif event == 'Stop':
        reason = str(payload.get('terminationReason') or '').upper()
        if reason == 'USER_CANCELED':
            state = 'idle'
        elif reason in STOP_ERROR_REASONS or payload.get('error'):
            state = 'error'
        else:
            state = 'done'
    else:
        return None

    label = sanitize_label(label)
    if source != 'codex' and label.upper().startswith('CODEX '):
        label = ''

    result = {
        'source': source,
        'session': hashlib.sha256(session.encode('utf-8')).hexdigest(),
        'state': state,
    }
    if label:
        result['label'] = label
    return result


def response_for(payload):
    event = payload.get('hookEventName') if isinstance(payload, dict) else ''
    if event in ('PreToolUse', 'Stop'):
        return {'decision': 'allow'}
    return {}


def _post_once(port, body):
    conn = http.client.HTTPConnection('127.0.0.1', port, timeout=0.25)
    try:
        conn.request(
            'POST',
            '/event',
            body,
            {'Content-Type': 'application/json', 'Content-Length': str(len(body))},
        )
        with conn.getresponse() as resp:
            return resp.status
    finally:
        conn.close()


def _find_pythonw():
    candidates = [
        Path.home() / '.cache' / 'codex-runtimes' / 'codex-primary-runtime' / 'dependencies' / 'python' / 'pythonw.exe',
        Path(sys.executable).with_name('pythonw.exe'),
        Path(sys.executable),
    ]
    for path in candidates:
        if path.is_file():
            return str(path)
    return None


def _launch_bridge(port):
    if os.environ.get('STACKCHAN_AUTO_START', '1').strip().lower() in ('0', 'false', 'no', 'off'):
        return False
    bridge_script = _bridge_script()
    if not bridge_script.is_file():
        return False
    pythonw = _find_pythonw()
    if not pythonw:
        return False

    # Debounce concurrent hook launches within 3 seconds.
    stamp = Path(tempfile.gettempdir()) / f'stackchan-agy-launch-{port}.ts'
    now = time.time()
    try:
        if stamp.is_file() and now - stamp.stat().st_mtime < 3.0:
            return False
        stamp.write_text(str(now), encoding='ascii')
    except OSError:
        pass

    cmd = [pythonw, '-E', '-s', '-B', str(bridge_script), '--desktop']
    if port != 47653:
        cmd.extend(['--bridge-port', str(port)])

    flags = 0
    if sys.platform == 'win32':
        flags = (
            getattr(subprocess, 'CREATE_NO_WINDOW', 0x08000000)
            | getattr(subprocess, 'DETACHED_PROCESS', 0x00000008)
            | getattr(subprocess, 'CREATE_NEW_PROCESS_GROUP', 0x00000200)
        )
    try:
        subprocess.Popen(
            cmd,
            cwd=str(bridge_script.parents[1]),
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            close_fds=True,
            creationflags=flags,
        )
        return True
    except OSError:
        return False


def send(event):
    if not event:
        return
    try:
        port = int(os.environ.get('STACKCHAN_BRIDGE_PORT', '47653'))
        body = json.dumps(event).encode('utf-8')
    except (ValueError, OverflowError, TypeError, RecursionError):
        return

    try:
        _post_once(port, body)
        return
    except (OSError, http.client.HTTPException):
        pass

    if event.get('state') == 'idle':
        return
    if _launch_bridge(port):
        for _ in range(3):
            time.sleep(0.15)
            try:
                _post_once(port, body)
                return
            except (OSError, http.client.HTTPException):
                continue


def main():
    payload = None
    try:
        raw = sys.stdin.buffer.read()
        if raw:
            payload = json.loads(raw)
        send(decode(payload))
    except (ValueError, OSError, RecursionError):
        pass
    print(json.dumps(response_for(payload)))


if __name__ == '__main__':
    main()

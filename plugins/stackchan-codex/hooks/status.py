"""Local, advisory Codex hook. Never forward the original payload or tool names."""
import hashlib
import http.client
import json
import os
import re
import sys

PHASES = {
    'UserPromptSubmit': 'thinking', 'PreModelRequest': 'thinking',
    'PermissionRequest': 'waiting', 'PostToolUse': 'thinking',
    'PreCompact': 'thinking', 'PostCompact': 'thinking',
    'Stop': 'done', 'Interrupt': 'idle', 'SessionEnd': 'idle',
}


# Classify command positions, not arbitrary substrings in prompts or filenames.
# This is a display heuristic, not a shell parser. Never run or send the command.
COMMANDS = {
    'coding': {'apply_patch', 'set-content', 'add-content', 'out-file', 'new-item',
               'copy-item', 'move-item', 'rename-item', 'mkdir', 'touch', 'tee'},
    'searching': {'rg', 'grep', 'find', 'findstr', 'select-string', 'fd', 'sls'},
    'reading': {'cat', 'ls', 'dir', 'head', 'tail', 'type', 'get-content', 'get-childitem',
                'get-item', 'get-filehash', 'get-command', 'get-location', 'get-process',
                'get-ciminstance', 'test-path', 'resolve-path', 'gc', 'gci', 'pwd', 'tree'},
}
SHELLS = {'bash', 'shell', 'shell_command', 'exec_command', 'powershell', 'pwsh', 'terminal'}


def command_detail(args):
    if isinstance(args, dict):
        cmd = args.get('command') or args.get('cmd')
    else:
        cmd = args
    if isinstance(cmd, list):
        cmd = ' '.join(x for x in cmd if isinstance(x, str))
    if not isinstance(cmd, str):
        return 'running', ''
    cmd = cmd[:16384].casefold().strip()
    unwrapped = re.sub(r'^.*?\b(?:pwsh|powershell|bash|sh|cmd)(?:\.exe)?["\']?\s+(?:-\w+\s+)*?(?:-command|-c|-lc|/c)\s+', '', cmd)
    if cmd != unwrapped and len(unwrapped) > 1 and unwrapped[0] in (chr(34), chr(39)) and unwrapped[-1] == unwrapped[0]:
        unwrapped = unwrapped[1:-1]
    cmd = unwrapped
    # Do not match separators inside ordinary quoted strings.
    cmd = re.sub(r"\"[^\"\n]*\"|'[^'\n]*'", ' VALUE ', cmd)
    phases = set()
    detail = ''
    for part in re.split(r'[;\n|&{}]', cmd):
        part = re.sub(r'^\s*\$[\w:]+\s*=\s*', '', part).strip()
        words = part.split(None, 2)
        if not words:
            continue
        name = re.split(r'[/\\]', words[0])[-1].removesuffix('.exe')
        if re.search(r'\.(write_text|write_bytes)\s*\(', part):
            phases.add('coding')
        if name in ('pytest', 'ctest') or re.match(
                r'^(?:python[\d.]* (?:-m (?:pytest|unittest))|node --test|(?:npm|pnpm|yarn|cargo|go|dotnet) (?:run )?test)(?:\s|$)', part):
            phases.add('running')
            detail = 'TESTING'
        elif name == 'make' or re.match(r'^(?:cmake --build|(?:npm|pnpm|yarn|cargo|go|dotnet) (?:run )?build)(?:\s|$)', part):
            phases.add('running')
            detail = 'BUILDING'
        if name == 'git' and len(words) > 1:
            if words[1] in ('status', 'show', 'log', 'diff', 'ls-files', 'branch'):
                phases.add('reading')
            elif words[1] == 'grep':
                phases.add('searching')
        for phase, names in COMMANDS.items():
            if name in names:
                phases.add(phase)
        if name in ('pytest', 'ctest', 'npm', 'pnpm', 'cargo', 'node', 'dotnet', 'go', 'make', 'cmake') or name.startswith('python'):
            phases.add('running')
    phase = next((phase for phase in ('coding', 'running', 'searching', 'reading') if phase in phases), 'running')
    return phase, detail if phase == 'running' else ''


def tool_detail(name, args):
    name = name.casefold() if isinstance(name, str) else ''
    short = name.split('__')[-1].split('.')[-1]
    if short in SHELLS:
        return command_detail(args)
    if short in ('request_user_input', 'ask_user_question', 'askuserquestion'):
        return 'other', ''
    if short in ('websearch', 'web_search', 'web_search_call', 'search_web', 'web_search_preview') or (
            name in ('web.run', 'mcp__web__run') and isinstance(args, dict) and args.get('search_query')):
        return 'searching', 'WEBSEARCHING'
    if short in ('webfetch', 'web_fetch', 'open_page') or name in ('web.run', 'mcp__web__run'):
        return 'reading', ''
    if short == 'update_plan':
        return 'thinking', 'PLANNING'
    if short == 'write_stdin':
        return 'running', ''
    if re.search(r'(?:^|_)(?:search|grep|glob|find|lookup)(?:_|$)', short):
        return 'searching', ''
    if short in ('edit', 'multiedit', 'write', 'applypatch', 'apply_patch', 'patch', 'notebookedit') or re.search(
            r'(?:^|_)(?:edit|write|create|save|replace|patch|update)_(?:file|text|code|lines)(?:_|$)', short):
        return 'coding', ''
    if re.search(r'(?:^|_)(?:read|list|inspect|view|open|get_file|snapshot)(?:_|$)', short):
        return 'reading', ''
    if re.search(r'(?:^|_)(?:run|exec|test|terminal|repl)(?:_|$)', short):
        return 'running', ''
    return 'other', ''


def tool_phase(name, args):
    return tool_detail(name, args)[0]


def decode(payload):
    if not isinstance(payload, dict):
        return None
    event, session = payload.get('hook_event_name'), payload.get('session_id')
    if not isinstance(session, str) or not session or not isinstance(event, str):
        return None
    label = 'COMPACTING' if event == 'PreCompact' else ''
    if event == 'PreToolUse':
        state, label = tool_detail(payload.get('tool_name'), payload.get('tool_input'))
    elif event == 'PostModelRequest' and payload.get('status') == 'failed':
        state = 'error'
    elif event in PHASES:
        state = PHASES[event]
    else:
        return None
    result = {'source': 'codex', 'session': hashlib.sha256(session.encode()).hexdigest(), 'state': state}
    if label:
        result['label'] = label
    return result


def send(event):
    try:
        if event:
            port = int(os.environ.get('STACKCHAN_BRIDGE_PORT', '47653'))
            connection = http.client.HTTPConnection('127.0.0.1', port, timeout=0.3)
            try:
                connection.request('POST', '/event', json.dumps(event), {'Content-Type': 'application/json'})
                connection.getresponse().close()
            finally:
                connection.close()
    except (ValueError, OverflowError, OSError, http.client.HTTPException, RecursionError):
        pass  # A missing bridge or malformed input must never affect a turn.


def main():
    try:
        send(decode(json.load(sys.stdin.buffer)))
    except (ValueError, OSError, RecursionError):
        pass
    print('{}')


if __name__ == '__main__':
    main()

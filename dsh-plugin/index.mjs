// DeepSeek Harness → StackChan status bridge.
// Observes the session log and forwards only a hashed session token plus a coarse
// phase to the local bridge (127.0.0.1:47653 by default). Prompts, tool arguments and
// tool output never leave this process. The plugin also supervises the local bridge so
// no separate terminal window is needed.
import { createHash } from 'node:crypto';
import { request } from 'node:http';
import { connect } from 'node:net';
import { spawn } from 'node:child_process';
import { appendFileSync, existsSync, readFileSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

export const name = 'stackchan-status';
export const inject = ['sessions', 'webServer'];

// The bridge lives next to this package (repo layout) or one level up (plugin installed
// inside the project). Resolve it at runtime instead of hard-coding an absolute path.
const PACKAGE_DIR = dirname(fileURLToPath(import.meta.url));

// Tunables live in %USERPROFILE%/.dsh/stackchan-status.json (all keys optional) and
// can be overridden by environment variables. A plain JSON file keeps this host
// plugin dependency-free; DSH's Config schema needs a Cordis Schema instance.
const SETTINGS_FILE = join(homedir(), '.dsh', 'stackchan-status.json');

const BRIDGE_HOST = '127.0.0.1';
const LOG_FILE = join(homedir(), '.dsh', 'stackchan-plugin.log');
const CODEX_PYTHON = join(
  homedir(), '.cache', 'codex-runtimes', 'codex-primary-runtime', 'dependencies', 'python', 'python.exe',
);

const log = message => {
  try {
    appendFileSync(LOG_FILE, `${new Date().toISOString()} ${message}\n`);
  } catch {
    // logging must never break the plugin
  }
};

// Classify DSH tools into one coarse phase and, only when the host gives a real
// signal for it, one fixed uppercase detail label. Arguments are inspected
// locally and never leave this process. This is a display heuristic, not a shell
// parser: unknown or malformed input falls back to a plain phase.
const OTHER = { state: 'other' };
const READING = { state: 'reading' };
const SEARCHING = { state: 'searching' };
const CODING = { state: 'coding' };
const RUNNING = { state: 'running' };
const activityRank = { other: 0, thinking: 1, reading: 2, searching: 3, coding: 4, running: 5 };
const shortName = raw => {
  const name = typeof raw === 'string' ? raw.toLowerCase() : '';
  return name.split('__').pop().split('.').pop();
};

const SHELL_TOOLS = new Set([
  'pwsh', 'powershell', 'bash', 'sh', 'zsh', 'shell', 'shell_command', 'exec_command', 'terminal', 'cmd',
]);
const SHELL_NAMES = new Set(['pwsh', 'powershell', 'bash', 'sh', 'zsh', 'cmd']);
const WEB_SEARCH_TOOLS = new Set([
  'web_search', 'websearch', 'web_search_call', 'search_web', 'web_search_preview',
]);
const WEB_FETCH_TOOLS = new Set(['web_fetch', 'webfetch', 'open_page']);
const PLAN_TOOLS = new Set(['todo_write', 'update_plan']);
const READ_TOOLS = new Set(['read', 'read_file', 'read_image', 'read_mcp_resource']);
const SEARCH_TOOLS = new Set(['grep', 'glob']);
const WRITE_TOOLS = new Set([
  'edit', 'write', 'apply_patch', 'applypatch', 'multiedit', 'notebookedit', 'patch', 'str_replace_editor',
]);
const COMMAND_PHASES = {
  coding: new Set(['set-content', 'add-content', 'out-file', 'new-item', 'copy-item', 'move-item',
    'rename-item', 'mkdir', 'touch', 'tee']),
  searching: new Set(['rg', 'grep', 'findstr', 'select-string', 'sls', 'fd', 'find']),
  reading: new Set(['cat', 'ls', 'dir', 'head', 'tail', 'type', 'get-content', 'get-childitem',
    'get-item', 'get-filehash', 'get-command', 'get-location', 'get-process', 'get-ciminstance',
    'test-path', 'resolve-path', 'gc', 'gci', 'pwd', 'tree']),
};
const COMMAND_LIMIT = 16384;
const ARGUMENT_LIMIT = 64 * 1024;

// Unwrap a recognisable shell invocation (pwsh -Command "...", cmd /c "...", ...)
// so the command it carries can still be classified.
function unwrapShell(text) {
  let rest = text.trim();
  if (rest.startsWith('&')) rest = rest.slice(1).trim();
  let program;
  if (rest.startsWith('"') || rest.startsWith("'")) {
    const quote = rest[0];
    const end = rest.indexOf(quote, 1);
    if (end === -1) return text;
    program = rest.slice(1, end);
    rest = rest.slice(end + 1).trim();
  } else {
    const match = rest.match(/^(\S+)\s*([\s\S]*)$/);
    if (!match) return text;
    program = match[1];
    rest = match[2].trim();
  }
  const base = program.toLowerCase().replace(/^.*[\\/]/, '').replace(/\.exe$/, '');
  if (!SHELL_NAMES.has(base)) return text;
  const match = rest.match(/^(?:(?:-[a-z]+|--[a-z-]+|\/[a-z])\s+)*(?:-command|-c|-lc|\/c)\s+([\s\S]+)$/i);
  if (!match) return text;
  let inner = match[1].trim();
  if (inner.length > 1 && (inner[0] === '"' || inner[0] === "'") && inner[inner.length - 1] === inner[0]) {
    inner = inner.slice(1, -1);
  }
  return inner;
}

// Split on separators outside quotes so a quoted literal is never mistaken for a command.
function splitSegments(text) {
  const parts = [];
  let current = '';
  let quote = '';
  for (const ch of text) {
    if (quote) {
      current += ch;
      if (ch === quote) quote = '';
      continue;
    }
    if (ch === '"' || ch === "'") { quote = ch; current += ch; continue; }
    if (';\n|&{}()'.includes(ch)) { parts.push(current); current = ''; continue; }
    current += ch;
  }
  parts.push(current);
  return parts;
}

function tokensOf(segment) {
  const tokens = [];
  let token = '';
  let quote = '';
  for (const ch of segment) {
    if (quote) {
      if (ch === quote) quote = '';
      else token += ch;
      continue;
    }
    if (ch === '"' || ch === "'") { quote = ch; continue; }
    if (/\s/.test(ch)) {
      if (token) { tokens.push(token); token = ''; }
      continue;
    }
    token += ch;
  }
  if (token) tokens.push(token);
  return tokens;
}

function classifySegment(tokens) {
  let i = 0;
  while (i < tokens.length && (tokens[i] === '&' || tokens[i] === '.')) ++i;
  if (i >= tokens.length) return null;
  if (/^\$[\w:]+$/.test(tokens[i]) && (i + 1 >= tokens.length || tokens[i + 1] === '=')) return null;
  if (/^\$[\w:]+=/.test(tokens[i])) return null;
  const name = tokens[i].toLowerCase().replace(/^.*[\\/]/, '').replace(/\.exe$/, '');
  const args = tokens.slice(i + 1).map(arg => arg.toLowerCase());
  const python = /^python(\d+(\.\d+)?)?$/.test(name);
  const sub = args[0] ?? '';

  if (name === 'git') {
    if (sub === 'grep') return { phase: 'searching', detail: '' };
    if (['diff', 'status', 'show', 'log', 'ls-files', 'branch'].includes(sub)) return { phase: 'reading', detail: '' };
    return { phase: 'running', detail: '' };
  }
  if (name === 'pytest' || name === 'ctest') return { phase: 'running', detail: 'TESTING' };
  if (python) {
    // `python -B -X utf8 -m unittest`: flags may precede -m.
    const module = args.indexOf('-m') === -1 ? '' : args[args.indexOf('-m') + 1];
    if (module === 'pytest' || module === 'unittest') return { phase: 'running', detail: 'TESTING' };
    if (module === 'pdb' || module === 'ipdb') return { phase: 'running', detail: 'DEBUGGING' };
  }
  if (name === 'node' && args.includes('--test')) return { phase: 'running', detail: 'TESTING' };
  if (name === 'node' && args.some(arg => arg.startsWith('--inspect'))) {
    return { phase: 'running', detail: 'DEBUGGING' };
  }
  if (name === 'npm' || name === 'pnpm' || name === 'yarn') {
    if (sub === 'test' || (sub === 'run' && args[1] === 'test')) return { phase: 'running', detail: 'TESTING' };
    if (sub === 'build' || (sub === 'run' && args[1] === 'build')) return { phase: 'running', detail: 'BUILDING' };
  }
  if (name === 'make') return { phase: 'running', detail: 'BUILDING' };
  if (name === 'cmake' && args.includes('--build')) return { phase: 'running', detail: 'BUILDING' };
  if (['cargo', 'go', 'dotnet'].includes(name)) {
    if (sub === 'test') return { phase: 'running', detail: 'TESTING' };
    if (sub === 'build') return { phase: 'running', detail: 'BUILDING' };
  }
  if (name === 'gdb' || name === 'lldb') return { phase: 'running', detail: 'DEBUGGING' };
  for (const [phase, names] of Object.entries(COMMAND_PHASES)) {
    if (names.has(name)) return { phase, detail: '' };
  }
  return { phase: 'running', detail: '' };
}

function commandDetail(rawArguments) {
  let args = null;
  if (rawArguments && typeof rawArguments === 'object' && !Array.isArray(rawArguments)) {
    args = rawArguments;
  } else if (typeof rawArguments === 'string' && rawArguments.length <= ARGUMENT_LIMIT) {
    try {
      const parsed = JSON.parse(rawArguments);
      if (parsed && typeof parsed === 'object' && !Array.isArray(parsed)) args = parsed;
    } catch {
      // malformed arguments: keep the plain running phase
    }
  }
  if (!args) return RUNNING;
  let command = args.command ?? args.cmd;
  if (Array.isArray(command)) command = command.filter(part => typeof part === 'string').join(' ');
  if (typeof command !== 'string') return RUNNING;
  command = command.slice(0, COMMAND_LIMIT).trim();
  if (!command) return RUNNING;

  const phases = new Set();
  const details = new Set();
  for (const segment of splitSegments(unwrapShell(command))) {
    const classified = classifySegment(tokensOf(segment));
    if (!classified) continue;
    phases.add(classified.phase);
    if (classified.detail) details.add(classified.detail);
  }
  const phase = ['coding', 'running', 'searching', 'reading'].find(candidate => phases.has(candidate)) || 'running';
  const label = phase === 'running' && details.size === 1 ? [...details][0] : '';
  return label ? { state: phase, label } : { state: phase };
}

function toolDetail(rawName, rawArguments) {
  const name = shortName(rawName);
  if (!name) return OTHER;
  if (WEB_SEARCH_TOOLS.has(name)) return { state: 'searching', label: 'WEBSEARCHING' };
  if (WEB_FETCH_TOOLS.has(name)) return READING;
  if (PLAN_TOOLS.has(name)) return { state: 'thinking', label: 'PLANNING' };
  if (SHELL_TOOLS.has(name)) return commandDetail(rawArguments);
  if (name === 'write_stdin') return RUNNING;
  if (READ_TOOLS.has(name)) return READING;
  if (SEARCH_TOOLS.has(name)) return SEARCHING;
  if (WRITE_TOOLS.has(name)) return CODING;
  return OTHER;
}

// Defaults, then the JSON file, then environment variables.
function loadSettings() {
  let file = {};
  try {
    if (existsSync(SETTINGS_FILE)) file = JSON.parse(readFileSync(SETTINGS_FILE, 'utf8'));
  } catch (err) {
    log(`settings file ignored: ${err.message}`);
  }
  const port = process.env.STACKCHAN_BRIDGE_PORT ?? file.bridgePort;
  return {
    comPort: process.env.STACKCHAN_COM_PORT ?? file.comPort ?? 'COM3',
    transport: process.env.STACKCHAN_TRANSPORT ?? file.transport ?? 'serial',
    bridgePort: Number(port ?? 47653) || 47653,
    autoStartBridge: process.env.STACKCHAN_AUTOSTART != null
      ? process.env.STACKCHAN_AUTOSTART !== '0'
      : file.autoStartBridge !== false,
    pythonPath: process.env.STACKCHAN_PYTHON ?? file.pythonPath ?? CODEX_PYTHON,
    workspacePath: process.env.STACKCHAN_WORKSPACE ?? file.workspacePath ?? '',
  };
}

// Concurrent tool calls and independent approvals stay separate per session.
export function makeObserver(send) {
  const sessions = new Map();
  const stateOf = id => {
    let value = sessions.get(id);
    if (!value) {
      sessions.set(id, value = {
        open: false,
        closed: false,
        seq: 0,
        anonymous: 0,
        policy: 'ask',
        calls: new Map(),
        waits: new Map(),
        responding: false,
        compacting: false,
      });
    }
    return value;
  };
  const winningCall = state => {
    let best;
    for (const call of state.calls.values()) {
      if (!best || activityRank[call.state] > activityRank[best.state] ||
          (activityRank[call.state] === activityRank[best.state] && call.seq > best.seq)) best = call;
    }
    return best;
  };
  const current = state => {
    if (state.waits.size) return { state: 'waiting' };
    const call = winningCall(state);
    if (call) return call.label ? { state: call.state, label: call.label } : { state: call.state };
    if (state.compacting) return { state: 'thinking', label: 'COMPACTING' };
    if (state.responding) return { state: 'thinking', label: 'RESPONDING' };
    if (state.open) return { state: 'thinking' };
    return { state: 'idle' };
  };

  return (session, event) => {
    if (typeof session?.id !== 'string' || !session.id) return;
    const id = createHash('sha256').update(session.id).digest('hex');
    const data = event?.data && typeof event.data === 'object' ? event.data : {};
    const state = stateOf(session.id);
    const emit = (next, label) => send(label
      ? { source: 'dsh', session: id, state: next, label }
      : { source: 'dsh', session: id, state: next });
    const emitCurrent = () => { const next = current(state); emit(next.state, next.label); };
    const settle = () => {
      if (!state.open && !state.waits.size && !state.calls.size && !state.compacting && !state.responding) {
        state.closed = true;
      }
    };

    switch (event?.type) {
      case 'turn/start':
        state.open = true;
        state.closed = false;
        state.calls.clear();
        state.waits.clear();
        state.responding = false;
        state.compacting = false;
        emitCurrent();
        break;
      case 'approval/policy':
        if (data.policy === 'ask' || data.policy === 'never') state.policy = data.policy;
        break;
      case 'approval/asked':
        if (state.closed) break;
        // Under 'never' the host rejects asks without prompting anyone, so that
        // audit event must not be shown as waiting for a person.
        if (state.policy !== 'never') {
          const key = typeof data.id === 'string' && data.id ? data.id : `anonymous:${state.anonymous++}`;
          state.waits.set(`approval:${key}`, true);
        }
        emitCurrent();
        break;
      case 'approval/decided':
        if (state.closed) break;
        if (typeof data.id === 'string') state.waits.delete(`approval:${data.id}`);
        emitCurrent();
        settle();
        break;
      case 'tool/call': {
        if (state.closed) break;
        const name = typeof data.name === 'string' ? data.name : '';
        const callId = typeof data.callId === 'string' && data.callId
          ? data.callId : `anonymous:${state.anonymous++}`;
        state.responding = false;
        if (shortName(name) === 'ask_user_question') {
          state.waits.set(`question:${callId}`, true);
        } else {
          const detail = toolDetail(name, data.arguments);
          state.calls.set(callId, { state: detail.state, label: detail.label ?? '', seq: ++state.seq });
        }
        emitCurrent();
        break;
      }
      case 'tool/result': {
        if (state.closed) break;
        // `tool/result` carries the id under message.source, not at the top level.
        const resultId = typeof data.callId === 'string' ? data.callId
          : typeof data.message?.source?.callId === 'string' ? data.message.source.callId
          : undefined;
        if (resultId !== undefined) {
          if (!state.waits.delete(`question:${resultId}`)) state.calls.delete(resultId);
        } else {
          let oldestKey;
          let oldestSeq = Infinity;
          for (const [key, call] of state.calls) {
            if (key.startsWith('anonymous:') && call.seq < oldestSeq) {
              oldestKey = key;
              oldestSeq = call.seq;
            }
          }
          if (oldestKey !== undefined) state.calls.delete(oldestKey);
        }
        emitCurrent();
        settle();
        break;
      }
      case 'turn/end': {
        if (state.closed) break;
        const kind = data.reason?.kind;
        state.open = false;
        state.responding = false;
        state.compacting = false;
        state.calls.clear();
        if (kind === 'completed') {
          state.waits.clear();
          emit('done');
          state.closed = true;
        } else if (kind === 'error' || kind === 'max-tokens' || kind === 'timeout') {
          state.waits.clear();
          emit('error');
          state.closed = true;
        } else if (kind === 'blocked' && state.waits.size) {
          emit('waiting');
        } else {
          state.waits.clear();
          emit('idle');
          state.closed = true;
        }
        break;
      }
      case 'compaction/start':
        state.closed = false;
        state.compacting = true;
        state.responding = false;
        emitCurrent();
        break;
      case 'compaction/end':
        if (!state.compacting) break;
        state.compacting = false;
        emitCurrent();
        settle();
        break;
      case 'agent/assistant-stream': {
        if (state.closed || !state.open) break;
        const frame = data.frame;
        if (!frame || typeof frame !== 'object') break;
        if (frame.type === 'start' || frame.type === 'end') {
          if (state.responding) { state.responding = false; emitCurrent(); }
        } else if (frame.type === 'chunk') {
          const chunk = frame.chunk;
          if (!state.responding && chunk?.type === 'text-delta'
              && typeof chunk.text === 'string' && chunk.text.length > 0) {
            state.responding = true;
            emitCurrent();
          }
        }
        break;
      }
      default:
        break;
    }
  };
}

function post(port, event) {
  return new Promise(resolve => {
    const body = JSON.stringify(event);
    const req = request({
      hostname: BRIDGE_HOST, port, path: '/event', method: 'POST',
      agent: false,
      headers: { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(body) },
    }, res => { res.resume(); resolve(); });
    req.setTimeout(350, () => req.destroy());
    req.on('error', () => resolve());
    req.end(body);
  });
}

function bridgeUp(port) {
  return new Promise(resolve => {
    const socket = connect({ host: BRIDGE_HOST, port });
    const settle = up => { socket.destroy(); resolve(up); };
    socket.setTimeout(400, () => settle(false));
    socket.once('connect', () => settle(true));
    socket.once('error', () => settle(false));
  });
}

// Start the local bridge only when nothing is listening on its port already. The PATH
// `python.exe` on some machines is the Microsoft Store stub, so prefer a runtime that
// is known to carry pyserial.
async function startBridge(settings) {
  const up = await bridgeUp(settings.bridgePort);
  log(`startBridge: port ${settings.bridgePort} listening=${up}`);
  if (up) return null;

  // Accept the repo layout (bridge beside the package) and the installed layout
  // (bridge one level up), so the same file works wherever it is placed.
  const roots = [settings.workspacePath, PACKAGE_DIR, dirname(PACKAGE_DIR)].filter(Boolean);
  const root = roots.find(candidate => existsSync(`${candidate}/bridge/bridge.py`)) ?? roots[0];
  const bridgePy = `${root}/bridge/bridge.py`;
  const ps1 = `${root}/start-bridge.ps1`;
  // pyserial may sit beside the bridge or in the project checkout one level up.
  const serialPath = [`${root}/.build/python`, `${dirname(root)}/.build/python`]
    .find(candidate => existsSync(`${candidate}/serial`)) ?? `${root}/.build/python`;

  const candidates = [settings.pythonPath, CODEX_PYTHON, 'python.exe'];
  let command = 'powershell.exe';
  let args = ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ps1, '-Port', settings.comPort];
  let options = { stdio: 'ignore', windowsHide: true };
  const python = candidates.find(candidate => candidate && existsSync(candidate));
  if (python && existsSync(bridgePy)) {
    command = python;
    // 'midi' targets a merged USB-MIDI firmware build; serial/auto/ble use the COM
    // port here and the shared bridge resolves BLE from the same settings file.
    args = settings.transport === 'midi'
      ? ['-B', bridgePy, '--midi']
      : ['-B', bridgePy, '--port', settings.comPort];
    args.push('--bridge-port', String(settings.bridgePort));
    if (process.platform === 'win32') {
      // The shared bridge monitors all supported desktop applications itself. Do not
      // let Electron closing its plugin host take Codex's serial connection down.
      const pythonw = python.replace(/python\.exe$/i, 'pythonw.exe');
      if (existsSync(pythonw)) command = pythonw;
      args.push('--desktop');
      options.detached = true;
    }
    options.env = { ...process.env, PYTHONPATH: serialPath };
    log(`startBridge: using ${python} transport=${settings.transport} (root=${root})`);
  } else if (!existsSync(ps1)) {
    log(`startBridge: no usable launcher (python=${python ?? 'none'}, script=${existsSync(ps1)})`);
    return null;
  }
  const child = spawn(command, args, options);
  if (options.detached) child.unref();
  log(`startBridge: spawned pid=${child.pid} port=${settings.comPort}`);
  child.on('error', err => log(`startBridge: spawn error ${err.message}`));
  child.on('exit', code => log(`startBridge: exited code=${code}`));
  return child;
}

// --- settings page backend ---------------------------------------------------

const DEFAULT_SETTINGS = {
  comPort: 'COM3',
  transport: 'serial',
  bridgePort: 47653,
  autoStartBridge: true,
  pythonPath: '',
  workspacePath: '',
};

function readSettingsFile() {
  try {
    if (!existsSync(SETTINGS_FILE)) return { ...DEFAULT_SETTINGS };
    return { ...DEFAULT_SETTINGS, ...JSON.parse(readFileSync(SETTINGS_FILE, 'utf8')) };
  } catch (err) {
    log(`settings read failed: ${err.message}`);
    return { ...DEFAULT_SETTINGS };
  }
}

function writeSettingsFile(next) {
  writeFileSync(SETTINGS_FILE, `${JSON.stringify(next, null, 2)}\n`, 'utf8');
}

// Enumerate the serial ports Windows knows about (no native module needed).
function listPorts() {
  return new Promise(resolve => {
    const child = spawn('powershell.exe', [
      '-NoProfile', '-Command', '[System.IO.Ports.SerialPort]::GetPortNames()',
    ], { windowsHide: true });
    let out = '';
    child.stdout?.on('data', chunk => { out += chunk; });
    child.on('error', () => resolve([]));
    child.on('close', () => {
      resolve(out.split(/\r?\n/).map(line => line.trim()).filter(Boolean).sort());
    });
  });
}

const SELF_TEST_STEPS = ['thinking', 'reading', 'searching', 'coding', 'running',
  'waiting', 'done', 'error', 'idle'];

function json(data, status = 200) {
  return new Response(JSON.stringify(data), {
    status,
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
  });
}

// Handler-style routes accept any method; `resource` routes answer GET/HEAD only.
function respond(res, status, data) {
  const body = JSON.stringify(data);
  res.statusCode = status;
  res.setHeader('Content-Type', 'application/json; charset=utf-8');
  res.setHeader('Content-Length', Buffer.byteLength(body));
  res.end(body);
}

async function readJsonBody(req) {
  const chunks = [];
  for await (const chunk of req) chunks.push(chunk);
  const text = Buffer.concat(chunks).toString('utf8').trim();
  return text ? JSON.parse(text) : {};
}

export function apply(ctx) {
  let settings = loadSettings();
  log(`apply() port=${settings.comPort} bridge=${settings.bridgePort} autoStart=${settings.autoStartBridge}`);

  // Serialize sends and coalesce queued transitions for the same session.
  const queue = new Map();
  let flushing = false;
  let disposed = false;
  let child = null;
  let cancelled = false;

  const restartBridge = async () => {
    if (child) {
      child.kill();
      child = null;
      await new Promise(resolve => setTimeout(resolve, 400));
    }
    if (!settings.autoStartBridge || cancelled) return;
    const proc = await startBridge(settings);
    if (proc && !cancelled) child = proc;
  };

  const observe = makeObserver(async event => {
    if (disposed) return;
    queue.set(event.session, event);
    if (flushing) return;
    flushing = true;
    try {
      while (!disposed && queue.size) {
        const [id, next] = queue.entries().next().value;
        queue.delete(id);
        await post(settings.bridgePort, next);
      }
    } finally {
      flushing = false;
    }
  });

  ctx.effect(() => {
    if (settings.autoStartBridge) {
      startBridge(settings).then(proc => {
        if (!proc) return;
        if (!cancelled) child = proc;
        else if (process.platform !== 'win32') proc.kill();
      });
    }
    const off = ctx.on('session/event', observe);
    // Live assistant text streams are process-local Host events, not durable
    // session events. They are the only real "started answering" signal.
    const offStream = ctx.on('agent/assistant-stream', payload => {
      const agent = payload?.agent;
      const frame = payload?.frame;
      if (typeof agent?.session?.id !== 'string' || !agent.session.id || !frame) return;
      observe(agent.session, { type: 'agent/assistant-stream', data: { frame } });
    });
    return () => {
      cancelled = true;
      disposed = true;
      queue.clear();
      off();
      if (typeof offStream === 'function') offStream();
      if (child && process.platform !== 'win32') child.kill();
    };
  }, 'stackchan-status: bridge supervision and session observer');

  // The settings page talks to these same-origin routes; the bridge itself refuses
  // browser origins by design, so every device action goes through this host half.
  ctx.effect(() => {
    const routes = [
      ctx.webServer.register({
        kind: 'exact',
        path: '/stackchan/config',
        resource: async () => json({
          config: settings,
          ports: await listPorts(),
          bridge: await bridgeUp(settings.bridgePort),
        }),
      }),
      ctx.webServer.register({
        kind: 'exact',
        path: '/stackchan/save',
        handler: async (req, res) => {
          if (req.method !== 'POST') return respond(res, 405, { error: 'POST only' });
          let patch;
          try {
            patch = await readJsonBody(req);
          } catch {
            return respond(res, 400, { error: 'invalid JSON' });
          }
          const allowed = ['comPort', 'bridgePort', 'autoStartBridge', 'pythonPath', 'workspacePath'];
          const next = { ...readSettingsFile() };
          for (const key of allowed) {
            if (patch[key] !== undefined) next[key] = patch[key];
          }
          try {
            writeSettingsFile(next);
          } catch (err) {
            return respond(res, 500, { error: String(err.message ?? err) });
          }
          settings = { ...settings, ...Object.fromEntries(allowed.filter(k => patch[k] !== undefined).map(k => [k, patch[k]])) };
          log(`settings saved: port=${settings.comPort} bridge=${settings.bridgePort}`);
          await restartBridge();
          respond(res, 200, { ok: true, config: settings });
        },
      }),
      ctx.webServer.register({
        kind: 'exact',
        path: '/stackchan/restart',
        handler: async (req, res) => {
          await restartBridge();
          // Give the fresh process a moment to bind before reporting its state.
          await new Promise(resolve => setTimeout(resolve, 1500));
          respond(res, 200, { ok: true, bridge: await bridgeUp(settings.bridgePort) });
        },
      }),
      ctx.webServer.register({
        kind: 'exact',
        path: '/stackchan/selftest',
        handler: async (req, res) => {
          if (!(await bridgeUp(settings.bridgePort))) {
            return respond(res, 409, { error: '无法连接到桥接程序，请检查启动设置。Bridge unavailable. Check startup settings.' });
          }
          log('selftest started');
          (async () => {
            for (const state of SELF_TEST_STEPS) {
              await post(settings.bridgePort, { source: 'dsh', session: 'stackchan-demo', state });
              await new Promise(resolve => setTimeout(resolve, 1800));
            }
            log('selftest finished');
          })().catch(err => log(`selftest failed: ${err.message}`));
          respond(res, 200, { ok: true, steps: SELF_TEST_STEPS });
        },
      }),
    ];
    return () => { for (const dispose of routes) dispose(); };
  }, 'stackchan-status: settings routes');
}

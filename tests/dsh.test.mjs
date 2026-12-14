import assert from 'node:assert/strict';
import { test } from 'node:test';
import { makeObserver } from '../dsh-plugin/index.mjs';

const session = { id: 'not-sent-in-clear' };
const FIXED_LABELS = new Set([
  'WEBSEARCHING', 'TESTING', 'BUILDING', 'DEBUGGING', 'PLANNING', 'RESPONDING', 'COMPACTING',
]);

function recorder() {
  const seen = [];
  const observe = makeObserver(event => seen.push(event));
  const fire = (type, data = {}) => observe(session, { type, data });
  return { seen, observe, fire };
}

// One tool/call on a fresh turn; returns the emitted event for that call.
function classify(name, rawArguments) {
  const seen = [];
  const observe = makeObserver(event => seen.push(event));
  observe(session, { type: 'turn/start', data: {} });
  observe(session, { type: 'tool/call', data: { name, callId: 'x', arguments: rawArguments } });
  assert.equal(seen.length, 2);
  return seen[1];
}

test('tool phases are specific and concurrent activities retain the highest-priority phase', () => {
  const seen = [];
  const observe = makeObserver(event => seen.push(event));
  for (const [type, data] of [
    ['turn/start', {}],
    ['tool/call', { name: 'read_file', callId: 'read' }],
    ['tool/call', { name: 'exec_command', callId: 'run' }],
    ['tool/result', { callId: 'run' }],
    ['tool/result', { callId: 'read' }],
    ['turn/end', { reason: { kind: 'completed' } }],
  ]) observe(session, { type, data });
  assert.deepEqual(seen.map(e => e.state), ['thinking', 'reading', 'running', 'reading', 'thinking', 'done']);
  assert.ok(seen.every(e => e.source === 'dsh' && /^[a-f0-9]{64}$/.test(e.session)));
  // Only fixed stage labels may travel; tool names and arguments never do.
  assert.ok(seen.every(e => e.label === undefined || FIXED_LABELS.has(e.label)));
  assert.ok(!JSON.stringify(seen).includes('read_file'));
  assert.ok(!JSON.stringify(seen).includes('exec_command'));
});

test('DSH: 恢复网页搜索标签，且不泄露参数', () => {
  const seen = [];
  const observe = makeObserver(e => seen.push(e));
  const fire = (type, data = {}) => observe(session, { type, data });
  const result = callId => fire('tool/result', { message: { source: { kind: 'tool', callId } } });
  fire('turn/start');
  fire('tool/call', { name: 'web_search', callId: 'w',
    arguments: JSON.stringify({ queries: ['PRIVATE_QUERY'] }) });
  fire('tool/call', { name: 'pwsh', callId: 't',
    arguments: JSON.stringify({ command: 'node --test PRIVATE_FILE' }) });
  result('t');
  result('w');
  fire('turn/end', { reason: { kind: 'completed' } });
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', ''], ['searching', 'WEBSEARCHING'], ['running', 'TESTING'],
    ['searching', 'WEBSEARCHING'], ['thinking', ''], ['done', ''],
  ]);
  assert.ok(!JSON.stringify(seen).includes('PRIVATE_'));
});

test('native DSH tools map to their real phase without inventing labels', () => {
  for (const [name, state] of [
    ['read', 'reading'], ['read_image', 'reading'], ['web_fetch', 'reading'],
    ['grep', 'searching'], ['glob', 'searching'],
    ['edit', 'coding'], ['write', 'coding'], ['apply_patch', 'coding'],
    ['frobnicate', 'other'],
  ]) {
    const event = classify(name);
    assert.equal(event.state, state, name);
    assert.equal(event.label, undefined, name);
  }
  assert.equal(classify('web_search').state, 'searching');
  assert.equal(classify('web_search').label, 'WEBSEARCHING');
  assert.equal(classify('todo_write').state, 'thinking');
  assert.equal(classify('todo_write').label, 'PLANNING');
});

test('pwsh commands are classified from the command position', () => {
  const cases = [
    [{ command: 'Get-Content a.txt' }, 'reading', ''],
    [{ command: 'Get-ChildItem' }, 'reading', ''],
    [{ command: 'Select-String -Pattern x' }, 'searching', ''],
    [{ command: 'rg foo' }, 'searching', ''],
    [{ command: 'Set-Content a.txt "x"' }, 'coding', ''],
    [{ command: 'Out-File -FilePath a.txt' }, 'coding', ''],
    [{ command: 'python app.py' }, 'running', ''],
    [{ command: 'node --test' }, 'running', 'TESTING'],
    [{ command: 'python -m unittest discover' }, 'running', 'TESTING'],
    [{ command: 'python -B -X utf8 -m unittest discover -s tests' }, 'running', 'TESTING'],
    [{ command: 'pytest -q' }, 'running', 'TESTING'],
    [{ command: 'npm test' }, 'running', 'TESTING'],
    [{ command: 'npm run build' }, 'running', 'BUILDING'],
    [{ command: 'cmake --build build' }, 'running', 'BUILDING'],
    [{ command: 'make' }, 'running', 'BUILDING'],
    [{ command: 'python -m pdb app.py' }, 'running', 'DEBUGGING'],
  ];
  for (const [args, state, label] of cases) {
    for (const raw of [JSON.stringify(args), args]) {
      const event = classify('pwsh', raw);
      assert.equal(event.state, state, JSON.stringify(args));
      assert.equal(event.label ?? '', label, JSON.stringify(args));
    }
  }
});

test('quoted text and composite commands do not invent details', () => {
  let event = classify('pwsh', JSON.stringify({ command: 'Write-Output "npm test"' }));
  assert.equal(event.state, 'running');
  assert.equal(event.label, undefined);

  event = classify('pwsh', JSON.stringify({ command: 'Get-Content a | Set-Content b' }));
  assert.equal(event.state, 'coding');
  assert.equal(event.label, undefined);

  event = classify('pwsh', JSON.stringify({ command: 'cd D:\\x; npm test' }));
  assert.equal(event.state, 'running');
  assert.equal(event.label, 'TESTING');

  event = classify('pwsh', JSON.stringify({ command: 'pwsh -NoProfile -Command "npm test"' }));
  assert.equal(event.label, 'TESTING');
});

test('shell arguments never throw and fall back to running', () => {
  for (const raw of [
    undefined, null, '', '{not json', '[]', 'null',
    JSON.stringify({ command: 42 }), JSON.stringify({ cmd: ['node', '--test'] }),
    JSON.stringify({ command: 'x'.repeat(70000) }), 'x'.repeat(70000),
  ]) {
    const event = classify('pwsh', raw);
    assert.equal(event.state, 'running');
  }
});

test('concurrent calls keep their own labels', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'pwsh', callId: 'b', arguments: JSON.stringify({ command: 'npm run build' }) });
  fire('tool/call', { name: 'pwsh', callId: 'r', arguments: JSON.stringify({ command: 'Get-Content a' }) });
  fire('tool/call', { name: 'pwsh', callId: 't', arguments: JSON.stringify({ command: 'node --test' }) });
  fire('tool/result', { callId: 't' });
  fire('tool/result', { callId: 'r' });
  fire('tool/result', { callId: 'b' });
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', ''],
    ['running', 'BUILDING'],
    ['running', 'BUILDING'],
    ['running', 'TESTING'],
    ['running', 'BUILDING'],
    ['running', 'BUILDING'],
    ['thinking', ''],
  ]);
});

test('waiting during a test restores the running test afterwards', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'pwsh', callId: 't', arguments: JSON.stringify({ command: 'node --test' }) });
  fire('approval/asked', { id: 'a' });
  fire('tool/call', { name: 'ask_user_question', callId: 'q' });
  fire('approval/decided', { id: 'a' });
  fire('tool/result', { callId: 'q' });
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', ''],
    ['running', 'TESTING'],
    ['waiting', ''],
    ['waiting', ''],
    ['waiting', ''],
    ['running', 'TESTING'],
  ]);
});

test('approval and user question remain independent', () => {
  const seen = [];
  const observe = makeObserver(event => seen.push(event.state));
  for (const [type, data] of [
    ['turn/start', {}],
    ['approval/asked', { id: 'a' }],
    ['tool/call', { name: 'ask_user_question', callId: 'q' }],
    ['approval/decided', { id: 'a' }],
    ['tool/result', { callId: 'unknown' }],
    ['tool/result', { message: { source: { kind: 'tool', callId: 'q' } } }],
    ['turn/end', { reason: { kind: 'completed' } }],
  ]) observe(session, { type, data });
  assert.deepEqual(seen, ['thinking', 'waiting', 'waiting', 'waiting', 'waiting', 'thinking', 'done']);
  assert.ok(!JSON.stringify(seen).includes('private'));
});

test('automatic rejection under the never policy is not a human prompt', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'pwsh', callId: 'r', arguments: JSON.stringify({ command: 'node app.js' }) });
  fire('approval/policy', { policy: 'never' });
  fire('approval/asked', { id: 'a' });
  fire('approval/decided', { id: 'a', outcome: 'rejected' });
  assert.deepEqual(seen.map(e => e.state), ['thinking', 'running', 'running', 'running']);
  assert.ok(seen.every(e => e.state !== 'waiting'));
});

test('turn end reasons report honestly', () => {
  for (const [kind, expected] of [
    ['completed', 'done'],
    ['error', 'error'],
    ['timeout', 'error'],
    ['max-tokens', 'error'],
    ['aborted', 'idle'],
    ['interrupted', 'idle'],
    ['blocked', 'idle'],
    ['unrecognized', 'idle'],
  ]) {
    const seen = [];
    const observe = makeObserver(event => seen.push(event.state));
    observe(session, { type: 'turn/start', data: {} });
    observe(session, { type: 'turn/end', data: { reason: { kind } } });
    assert.deepEqual(seen, ['thinking', expected], kind);
  }
});

test('blocked keeps a real pending question and releases it on the answer', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'ask_user_question', callId: 'q' });
  fire('turn/end', { reason: { kind: 'blocked' } });
  fire('tool/result', { callId: 'q' });
  assert.deepEqual(seen.map(e => e.state), ['thinking', 'waiting', 'waiting', 'idle']);
});

test('late results and duplicate ends do not overwrite a terminal state', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'read', callId: 'r' });
  fire('turn/end', { reason: { kind: 'completed' } });
  fire('tool/result', { callId: 'r' });
  fire('turn/end', { reason: { kind: 'completed' } });
  fire('approval/decided', { id: 'x' });
  assert.deepEqual(seen.map(e => e.state), ['thinking', 'reading', 'done']);
});

test('unknown or duplicate ids never clear other calls', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'pwsh', callId: 't', arguments: JSON.stringify({ command: 'node --test' }) });
  fire('tool/call', { name: 'read', callId: 'r' });
  fire('tool/result', { callId: 'nope' });
  fire('tool/result', { callId: 't' });
  fire('tool/result', { callId: 't' });
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', ''],
    ['running', 'TESTING'],
    ['running', 'TESTING'],
    ['running', 'TESTING'],
    ['reading', ''],
    ['reading', ''],
  ]);
});

test('anonymous results only pair anonymous calls', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'read' });
  fire('tool/call', { name: 'pwsh', arguments: JSON.stringify({ command: 'node --test' }) });
  fire('tool/result', {});
  assert.equal(seen.at(-1).state, 'running');
  assert.equal(seen.at(-1).label, 'TESTING');
  fire('tool/result', {});
  assert.deepEqual(seen.at(-1), { source: 'dsh', session: seen[0].session, state: 'thinking' });
});

test('sessions are independent', () => {
  const seen = [];
  const observe = makeObserver(event => seen.push(event));
  const a = { id: 'session-a' };
  const b = { id: 'session-b' };
  observe(a, { type: 'turn/start', data: {} });
  observe(b, { type: 'turn/start', data: {} });
  observe(a, { type: 'tool/call', data: { name: 'read', callId: 'r' } });
  observe(b, { type: 'tool/call', data: { name: 'pwsh', callId: 'x', arguments: JSON.stringify({ command: 'node --test' }) } });
  observe(b, { type: 'turn/end', data: { reason: { kind: 'completed' } } });
  observe(a, { type: 'tool/result', data: { callId: 'r' } });
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', ''],
    ['thinking', ''],
    ['reading', ''],
    ['running', 'TESTING'],
    ['done', ''],
    ['thinking', ''],
  ]);
  assert.notEqual(seen[0].session, seen[1].session);
  assert.equal(seen[0].session, seen[2].session);
});

test('planning, responding and compaction use host signals', () => {
  const { seen, fire } = recorder();
  fire('turn/start');
  fire('tool/call', { name: 'todo_write', callId: 'p' });
  fire('tool/result', { callId: 'p' });
  fire('agent/assistant-stream', { frame: { type: 'start' } });
  fire('agent/assistant-stream', { frame: { type: 'chunk', chunk: { type: 'reasoning-delta', text: 'hidden' } } });
  fire('agent/assistant-stream', { frame: { type: 'chunk', chunk: { type: 'text-delta', text: 'hi' } } });
  fire('agent/assistant-stream', { frame: { type: 'end' } });
  fire('compaction/start', {});
  fire('compaction/end', {});
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', ''],
    ['thinking', 'PLANNING'],
    ['thinking', ''],
    ['thinking', 'RESPONDING'],
    ['thinking', ''],
    ['thinking', 'COMPACTING'],
    ['thinking', ''],
  ]);
});

test('standalone compaction clears back to idle when no turn is open', () => {
  const { seen, fire } = recorder();
  fire('compaction/start', {});
  fire('compaction/end', {});
  assert.deepEqual(seen.map(e => [e.state, e.label ?? '']), [
    ['thinking', 'COMPACTING'],
    ['idle', ''],
  ]);
});

test('sent objects carry only protocol fields and fixed labels', () => {
  const { seen, fire } = recorder();
  const secret = 'PRIVATE_PATH_/secret/file.txt';
  fire('turn/start');
  fire('tool/call', { name: 'pwsh', callId: 'secret-call-id', arguments: JSON.stringify({ command: `node --test ${secret}` }) });
  fire('tool/call', { name: 'read', callId: 'r2', arguments: JSON.stringify({ file_path: secret }) });
  fire('approval/asked', { id: 'approval-secret' });
  fire('agent/assistant-stream', { frame: { type: 'chunk', chunk: { type: 'text-delta', text: secret } } });
  fire('tool/result', { callId: 'secret-call-id' });
  fire('tool/result', { callId: 'r2' });
  fire('approval/decided', { id: 'approval-secret' });
  fire('turn/end', { reason: { kind: 'completed' } });
  for (const event of seen) {
    assert.deepEqual(Object.keys(event).sort(), event.label === undefined
      ? ['session', 'source', 'state'] : ['label', 'session', 'source', 'state']);
    assert.equal(event.source, 'dsh');
    assert.match(event.session, /^[a-f0-9]{64}$/);
    assert.ok(event.label === undefined || FIXED_LABELS.has(event.label));
  }
  const text = JSON.stringify(seen);
  assert.ok(!text.includes('PRIVATE_'));
  assert.ok(!text.includes('secret-call-id'));
  assert.ok(!text.includes('approval-secret'));
});

import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import threading
import unittest

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / 'plugins' / 'stackchan-codex'
HOOK = PLUGIN / 'hooks'
sys.path[:0] = [str(ROOT / 'bridge'), str(HOOK)]
from bridge import DEMO_SESSION, Sessions, encode, listen
from events import STATES, post
from status import decode, PHASES, tool_phase


class SwitchingTests(unittest.TestCase):
    def setUp(self):
        self.now = 0
        self.sessions = Sessions(lambda: self.now)

    def frame(self):
        return encode(self.sessions.snapshot())

    def test_switch_same_phase_and_resume_other_agent(self):
        send = self.sessions.update
        send('dsh', 'same', 'coding', 'edit')
        self.assertEqual(self.frame(), b'SC 4 edit\n')
        send('codex', 'same', 'coding')
        self.assertTrue(self.sessions.changed.is_set())
        self.assertEqual(self.frame(), b'SC 4 CODEX CODING\n')
        send('dsh', 'same', 'thinking')
        self.assertEqual(self.frame(), b'SC 1\n')
        send('dsh', 'same', 'done')
        self.assertEqual(self.frame(), b'SC 4 CODEX CODING\n')
        send('codex', 'same', 'done')
        self.now = 2
        send('codex', 'same', 'idle')
        self.assertEqual(self.frame(), b'SC 7 CODEX DONE\n')
        self.now = 8
        self.assertEqual(self.frame(), b'SC 0\n')

    def test_waiting_demo_and_cancel(self):
        send = self.sessions.update
        send('dsh', 'a', 'waiting')
        send('codex', 'b', 'running')
        self.assertEqual(self.frame(), b'SC 6\n')
        send('codex', 'b', 'waiting')
        self.assertEqual(self.frame(), b'SC 6\n')  # DSH still owns the real wait
        self.sessions.confirm_approval(self.sessions.approval_candidates(), True)
        self.assertEqual(self.frame(), b'SC 6 CODEX WAITING\n')
        send('dsh', DEMO_SESSION, 'reading')
        self.assertEqual(self.frame(), b'SC 2\n')
        send('dsh', DEMO_SESSION, 'idle')
        send('dsh', 'a', 'running')
        self.assertEqual(self.frame(), b'SC 6 CODEX WAITING\n')
        send('codex', 'b', 'idle')
        self.assertEqual(self.frame(), b'SC 5\n')

    def test_every_codex_label_fits_legacy_frame(self):
        for number, state in enumerate(STATES[1:], 1):
            self.sessions.update('codex', 's', state)
            if state == 'waiting':
                self.sessions.confirm_approval(self.sessions.approval_candidates(), True)
            frame = self.frame()
            self.assertEqual(frame, f'SC {number} CODEX {state.upper()}\n'.encode())
            self.assertLessEqual(len(frame[5:-1]), 15)

    def test_hook_to_http_to_usb_with_dsh(self):
        with listen(0, self.sessions) as server:
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                post('dsh', 'existing', 'running', port=server.server_port)
                env = dict(os.environ, STACKCHAN_BRIDGE_PORT=str(server.server_port), PLUGIN_ROOT=str(PLUGIN))
                cmd = [sys.executable, '-I', '-B', str(HOOK / 'status.py')]
                if os.name == 'nt':
                    cmd = json.loads((HOOK / 'hooks.json').read_text())['hooks']['PreToolUse'][0]['hooks'][0]['commandWindows']
                for event, frame in [('PreToolUse', b'SC 3 CODEX SEARCHING\n'), ('Stop', b'SC 5\n')]:
                    data = dict(session_id='private', hook_event_name=event, tool_name='Bash',
                                tool_input={'command': 'rg private'}, prompt='secret')
                    result = subprocess.run(cmd, input=json.dumps(data), capture_output=True,
                                            env=env, timeout=5, check=True, text=True)
                    self.assertEqual(json.loads(result.stdout), {})
                    self.assertEqual(self.frame(), frame)
            finally:
                server.shutdown()
                thread.join()


class PluginTests(unittest.TestCase):
    def test_events_and_privacy(self):
        hooks = json.loads((HOOK / 'hooks.json').read_text())['hooks']
        self.assertEqual(set(hooks), set(PHASES) | {'PreToolUse', 'PostModelRequest'})
        for event, state in dict(PHASES, PreToolUse='coding', PostModelRequest='error').items():
            result = decode(dict(hook_event_name=event, session_id='raw', tool_name='apply_patch',
                                 status='failed', prompt='secret', tool_response='secret'))
            expected = {'source':'codex', 'session':hashlib.sha256(b'raw').hexdigest(), 'state':state}
            if event == 'PreCompact':
                expected['label'] = 'COMPACTING'
            self.assertEqual(result, expected)
        for bad in [None, [], {}, {'session_id':'a', 'hook_event_name':'NotAnEvent'},
                    {'session_id':'a', 'hook_event_name':'PostModelRequest', 'status':'completed'}]:
            self.assertIsNone(decode(bad))

    def test_bridge_copies(self):
        for file in ('bridge.py', 'events.py', 'desktop.py', 'display.py', 'ble_transport.py'):
            for base in ('dsh-plugin',):
                self.assertEqual((ROOT / 'bridge' / file).read_bytes(), (ROOT / base / 'bridge' / file).read_bytes())

class ActionTests(unittest.TestCase):
    def test_common_tools(self):
        for name, args, phase in [
            ('Bash', {'command': 'Get-Content -Path foo.txt'}, 'reading'),
            ('exec_command', {'cmd':'$a=0; Get-ChildItem . | Select-Object Name'}, 'reading'),
            ('shell', {'command':['pwsh.exe', '-NoProfile', '-Command', 'rg foo']}, 'searching'),
            ('Bash', {'command': 'git diff -- cached'}, 'reading'),
            ('Bash', {'command': 'Get-Content x | Select-String abc'}, 'searching'),
            ('Bash', {'command': 'Get-Content x; Set-Content y'}, 'coding'),
            ('Bash', {'command': 'Write-Output "a; Set-Content file"'}, 'running'),
            ('Bash', {'command': 'Get-Content x; node --test tests'}, 'running'),
            ('Bash', {'command': 'pwsh.exe -Command "Get-Content foo"'}, 'reading'),
            ('Bash', {'command': 'cat text; rg --files'}, 'searching'),
            ('functions.exec_command', {'cmd': 'python -m unittest'}, 'running'),
            ('functions.write_stdin', {}, 'running'), ('functions.apply_patch', {}, 'coding'),
            ('mcp__docs__read_file', {}, 'reading'), ('WebSearch', {}, 'searching'),
            ('request_user_input', {}, 'other'), ('unrecognized', {}, 'other')]:
            with self.subTest(name=name, args=args):
                self.assertEqual(tool_phase(name, args), phase)

    def test_tool_follows_only_real_events(self):
        now = [0]
        sessions = Sessions(lambda: now[0])
        sessions.update('codex', 'c', 'reading')
        self.assertEqual(sessions.snapshot(), ('reading', 'CODEX READING'))
        now[0] = 0.01
        sessions.update('codex', 'c', 'thinking')
        self.assertEqual(sessions.snapshot(), ('thinking', 'CODEX THINKING'))
        sessions.update('codex', 'c', 'coding')
        now[0] = 20
        self.assertEqual(sessions.snapshot()[0], 'coding')
        sessions.update('codex', 'c', 'thinking')
        self.assertEqual(sessions.snapshot()[0], 'thinking')

    def test_detail_labels_are_fixed_and_private(self):
        sessions = Sessions()
        for name, args, detail in [
                ('WebSearch', {'query': 'secret'}, 'WEBSEARCHING'),
                ('web.run', {'search_query': ['secret']}, 'WEBSEARCHING'),
                ('mcp__repo__search', {}, 'SEARCHING'),
                ('mcp__project__create_thread', {}, 'OTHER'),
                ('update_plan', {}, 'PLANNING'),
                ('Bash', {'command': 'npm run build'}, 'BUILDING'),
                ('Bash', {'command': 'node --test tests'}, 'TESTING'),
                ('Bash', {'command': 'Set-Content x secret'}, 'CODING')]:
            data = decode(dict(hook_event_name='PreToolUse', session_id='secret', tool_name=name, tool_input=args))
            self.assertNotIn('secret', json.dumps(data))
            sessions.update(**data)
            self.assertEqual(sessions.snapshot()[1], 'CODEX ' + detail)
            self.assertLessEqual(len(encode(sessions.snapshot()).rstrip()), 24)
        sessions.update('codex', data['session'], 'searching', 'secret')
        self.assertEqual(sessions.snapshot()[1], 'CODEX SEARCHING')

    def test_interrupts_are_immediate(self):
        for state in ('done','error','idle','searching'):
            sessions = Sessions()
            sessions.update('codex','c','running')
            sessions.update('codex','c','thinking')
            sessions.update('codex','c',state)
            self.assertEqual(sessions.snapshot()[0], state)
        sessions.update('codex','c','thinking')
        sessions.update('dsh','d','coding')
        self.assertEqual(sessions.snapshot(), ('coding',''))
        sessions.update('dsh','d','thinking')
        self.assertEqual(sessions.snapshot(), ('thinking',''))

    def test_tool_after_approval_and_privacy(self):
        sessions = Sessions()
        payload = dict(session_id='private', tool_name='Bash', tool_input={'command':'rg private'},
                       tool_response='private', prompt='private')
        for event, expected in [('PreToolUse','searching'), ('PermissionRequest','searching'),
                                ('PostToolUse','thinking'), ('PreModelRequest','thinking'), ('Stop','done')]:
            data = decode(dict(payload, hook_event_name=event))
            self.assertNotIn('private', json.dumps(data))
            sessions.update(**data)
            self.assertEqual(sessions.snapshot()[0], expected)


class LiveStreamTests(unittest.TestCase):
    def test_live_cli_search_and_completion_only(self):
        from stream import Stream
        stream = Stream()
        sessions = Sessions()
        stream.decode(dict(type='thread.started', thread_id='private'))
        item = dict(type='web_search', id='ws_1', query='private')
        self.assertIsNone(stream.decode(dict(type='item.completed', item=item)))
        for name, frame in [('turn.started', b'SC 1 CODEX THINKING\n'),
                            ('item.started', b'SC 3 CODEX WEBSEARCHING\n'),
                            ('item.completed', b'SC 1 CODEX THINKING\n'),
                            ('turn.completed', b'SC 7 CODEX DONE\n')]:
            event = stream.decode(dict(type=name, item=item))
            self.assertNotIn('private', json.dumps(event))
            sessions.update(**event)
            self.assertEqual(encode(sessions.snapshot()), frame)

    def test_app_server_overlap_and_interruption(self):
        from stream import Stream
        stream = Stream()
        def event(name, kind, key, thread='a'):
            return stream.decode(dict(method=name, params=dict(threadId=thread, item=dict(type=kind, id=key))))
        self.assertEqual(event('item/started', 'webSearch', 's')['label'], 'WEBSEARCHING')
        self.assertEqual(event('item/started', 'fileChange', 'f')['state'], 'coding')
        self.assertIsNone(event('item/completed', 'fileChange', 'f', 'b'))
        self.assertEqual(event('item/completed', 'fileChange', 'f')['label'], 'WEBSEARCHING')
        end = stream.decode(dict(method='turn/completed', params=dict(threadId='a', turn=dict(status='interrupted'))))
        self.assertEqual(end['state'], 'idle')
        self.assertIsNone(event('item/completed', 'webSearch', 's'))

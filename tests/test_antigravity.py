import hashlib
import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
MODULE_PATH = ROOT / 'plugins' / 'stackchan-antigravity' / 'scripts' / 'status.py'
SPEC = importlib.util.spec_from_file_location('stackchan_antigravity_status', MODULE_PATH)
status = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(status)


class AntigravityStatusTests(unittest.TestCase):
    def test_mutually_exclusive_tool_mapping(self):
        cases = [
            ('read_file', {}, ('reading', '')),
            ('edit_file', {}, ('coding', '')),
            ('search_web', {}, ('searching', 'WEBSEARCHING')),
            ('update_steps', {}, ('thinking', 'PLANNING')),
            ('ask_question', {}, ('waiting', '')),
            ('run_command', {'command': 'pytest -q'}, ('running', 'TESTING')),
            ('run_command', {'command': 'cargo build'}, ('running', 'BUILDING')),
            ('run_command', {'command': 'gdb app.exe'}, ('running', 'DEBUGGING')),
        ]
        for name, args, expected in cases:
            with self.subTest(name=name):
                self.assertEqual(status.tool_detail(name, args), expected)

    def test_decode_uses_agy_source_and_hashed_session(self):
        payload = {
            'hookEventName': 'PreToolUse',
            'conversationId': 'private-session',
            'toolCall': {'name': 'edit_file', 'args': {}},
        }
        self.assertEqual(status.decode(payload), {
            'source': 'antigravity',
            'session': hashlib.sha256(b'private-session').hexdigest(),
            'state': 'coding',
        })

    def test_stop_mapping(self):
        base = {'hookEventName': 'Stop', 'conversationId': 's'}
        self.assertEqual(status.decode(base | {'terminationReason': 'NO_TOOL_CALL'})['state'], 'done')
        self.assertEqual(status.decode(base | {'terminationReason': 'ERROR'})['state'], 'error')
        self.assertEqual(status.decode(base | {'terminationReason': 'USER_CANCELED'})['state'], 'idle')

    def test_bridge_path_comes_from_environment(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            bridge = root / 'bridge' / 'bridge.py'
            bridge.parent.mkdir()
            bridge.write_text('# test', encoding='ascii')
            with patch.dict(status.os.environ, {'STACKCHAN_WORKSPACE': str(root)}, clear=False):
                self.assertEqual(status._bridge_script(), bridge)


if __name__ == '__main__':
    unittest.main()

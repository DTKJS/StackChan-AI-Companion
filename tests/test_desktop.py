import sys
from pathlib import Path
import unittest
from threading import Thread, Event
import socket
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'bridge'))
from bridge import Sessions, listen, run
from desktop import DesktopLifetime, source_for
from events import post


class LifecycleTests(unittest.TestCase):
    def test_process_selection(self):
        self.assertEqual(source_for('C:/WindowsApps/OpenAI.Codex_26.12/app/ChatGPT.exe'), 'codex')
        self.assertEqual(source_for('E:/DS Harness/DeepSeek Harness.exe'), 'dsh')
        self.assertEqual(source_for('C:/Users/example/AppData/Local/Programs/Antigravity/Antigravity.exe'), 'antigravity')
        self.assertIsNone(source_for('C:/Users/example/AppData/Local/Programs/Antigravity/resources/bin/language_server.exe'))
        self.assertIsNone(source_for('C:/WindowsApps/OpenAI.Codex_26.12/app/resources/codex.exe'))
        self.assertIsNone(source_for('C:/other/ChatGPT.exe'))

    def test_three_agent_lifecycle_exits_only_when_all_close(self):
        now, owners = [0], {'dsh', 'codex', 'antigravity'}
        lifetime = DesktopLifetime(lambda: owners.copy(), lambda: now[0])
        sessions = Sessions()
        self.assertTrue(lifetime.active(sessions))
        sessions.update('dsh', 's1', 'reading')
        sessions.update('codex', 's2', 'running')
        sessions.update('antigravity', 's3', 'coding')
        owners.remove('dsh')
        now[0] = 1
        self.assertTrue(lifetime.active(sessions))
        self.assertEqual(sessions.entries['dsh'], {})
        owners.remove('codex')
        now[0] = 2
        self.assertTrue(lifetime.active(sessions))
        self.assertEqual(sessions.entries['codex'], {})
        self.assertEqual(sessions.snapshot(), ('coding', 'AGY CODING'))
        sessions.update('antigravity', 's3', 'searching', 'WEBSEARCHING')
        self.assertEqual(sessions.snapshot(), ('searching', 'AGY WEBSEARCHING'))
        owners.remove('antigravity')
        now[0] = 3
        self.assertTrue(lifetime.active(sessions))
        self.assertEqual(sessions.snapshot()[0], 'idle')
        now[0] = 6
        self.assertFalse(lifetime.active(sessions))

    def test_both_launch_orders_and_cleanup(self):
        for first, second in [('dsh', 'codex'), ('codex', 'dsh')]:
            now, owners = [0], {first}
            lifetime = DesktopLifetime(lambda: owners.copy(), lambda: now[0])
            sessions = Sessions()
            self.assertTrue(lifetime.active(sessions))
            sessions.update(first, 'a', 'running')
            sessions.update(first, 'a', 'waiting')
            if first == 'codex':
                sessions.confirm_approval(sessions.approval_candidates(), True)
            owners.add(second)
            now[0] = 1
            self.assertTrue(lifetime.active(sessions))
            sessions.update(second, 'b', 'coding')
            self.assertEqual(sessions.snapshot()[0], 'waiting')
            owners.remove(first)
            now[0] = 2
            self.assertTrue(lifetime.active(sessions))
            self.assertEqual(sessions.snapshot()[0], 'coding')
            owners.clear()
            now[0] = 3
            self.assertTrue(lifetime.active(sessions))
            self.assertEqual(sessions.snapshot()[0], 'idle')
            now[0] = 5
            self.assertFalse(lifetime.active(sessions))

    def test_quick_reopen(self):
        now, owners = [0], set()
        lifetime = DesktopLifetime(lambda: owners.copy(), lambda: now[0])
        sessions = Sessions()
        self.assertTrue(lifetime.active(sessions))
        owners.add('codex')
        now[0] = 2
        self.assertTrue(lifetime.active(sessions))
        now[0] = 60
        self.assertTrue(lifetime.active(sessions))

    def test_actual_listener_exits_and_releases_port(self):
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        close = Event()
        lifetime = DesktopLifetime(lambda: set() if close.is_set() else {'codex'})
        thread = Thread(target=run, args=(None, True, None, port, lifetime), daemon=True)
        thread.start()
        try:
            for _ in range(40):
                try:
                    post('codex', 'test', 'thinking', port=port)
                    break
                except OSError:
                    time.sleep(0.05)
            else:
                self.fail('no listener')
            with self.assertRaises(OSError):
                with listen(port, Sessions()):
                    pass
        finally:
            close.set()
            thread.join(6)
        self.assertFalse(thread.is_alive())
        with listen(port, Sessions()):
            pass

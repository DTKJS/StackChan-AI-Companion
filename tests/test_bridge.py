import json
from pathlib import Path
import sys
from threading import Thread
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "bridge"))
from bridge import Sessions, checked_event, encode, listen
from events import post


class StatusTests(unittest.TestCase):
    def test_concurrent_sessions_use_priority(self):
        sessions = Sessions()
        sessions.update("dsh", "a", "reading", "read_file")
        sessions.update("dsh", "b", "waiting")
        self.assertEqual(sessions.snapshot(), ("waiting", ""))
        self.assertEqual(encode(sessions.snapshot()), b"SC 6\n")
        sessions.update("dsh", "b", "done")
        # reading outranks done, and it carries the live tool name.
        self.assertEqual(sessions.snapshot(), ("reading", "read_file"))
        self.assertEqual(encode(sessions.snapshot()), b"SC 2 read_file\n")
        sessions.update("dsh", "a", "idle")
        self.assertEqual(encode(sessions.snapshot()), b"SC 7\n")

    def test_terminal_status_expires(self):
        now = [10]
        sessions = Sessions(lambda: now[0])
        sessions.update("dsh", "a", "done")
        self.assertEqual(sessions.snapshot(), ("done", ""))
        now[0] += 9
        self.assertEqual(sessions.snapshot(), ("idle", ""))

    def test_invalid_and_extra_payloads(self):
        for data in [None, [], dict(source="dsh", session="x", state=[]),
                     dict(source="dsh", session="x", state="idle", prompt="ignored"),
                     dict(source="dsh", session="x", state="idle", label="x" * 16),
                     dict(source="dsh", session="x", state="idle", label="中文"),
                     dict(source="unknown", session="x", state="idle")]:
            with self.assertRaises(ValueError):
                checked_event(data)
        self.assertEqual(checked_event(dict(source="dsh", session="x", state="coding", label="pwsh")),
                         ("dsh", "x", "coding", "pwsh"))

    def test_http_to_firmware_frame(self):
        sessions = Sessions()
        with listen(0, sessions) as server:
            thread = Thread(target=server.serve_forever)
            thread.start()
            try:
                post("dsh", "example-session", "coding", port=server.server_port)
                self.assertEqual(encode(sessions.snapshot()), b"SC 4\n")
                with self.assertRaises(OSError):
                    post("dsh", "example-session", "unknown", port=server.server_port)
            finally:
                server.shutdown()
                thread.join()


if __name__ == "__main__":
    unittest.main()

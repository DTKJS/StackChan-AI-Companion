"""Codex native web search: test the OTLP path separately from tool hooks."""
from datetime import datetime, timezone
import hashlib
import http.client
import json
from pathlib import Path
import sys
from threading import Thread
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'bridge'))
from bridge import Sessions, encode, listen, web_events


THREAD = 'local-synthetic-thread'
SESSION = hashlib.sha256(THREAD.encode()).hexdigest()
WEB = b'SC 3 CODEX WEBSEARCHING\n'
THINK = b'SC 1 CODEX THINKING\n'


def record(kind, stamp, thread=THREAD, source='codex.sse_event'):
    fields = {'event.name': source, 'conversation.id': thread,
              'event.timestamp': datetime.fromtimestamp(stamp, timezone.utc).isoformat(),
              'event.kind': 'response.' + kind, 'arguments': 'PRIVATE', 'user.email': 'PRIVATE'}
    return {'timeUnixNano': '0', 'attributes': [{'key': k, 'value': {'stringValue': v}}
                                               for k, v in fields.items()]}


def payload(*rows):
    return {'resourceLogs': [{'scopeLogs': [{'logRecords': list(rows)}]}]}


class NativeSearchTests(unittest.TestCase):
    def setUp(self):
        self.time = 100
        self.sessions = Sessions(wall=lambda: self.time)
        self.sessions.update('codex', SESSION, 'thinking')
        self.time = 101

    def frame(self):
        return encode(self.sessions.snapshot())

    def push(self, *rows):
        self.sessions.web_batch(list(web_events(payload(*rows))))
        return self.frame()

    def test_http_to_serial_and_privacy(self):
        with listen(0, self.sessions) as server:
            worker = Thread(target=server.serve_forever)
            worker.start()
            try:
                for batch, frame in [([record('web_search_call.in_progress', 100.2),
                                      record('web_search_call.searching', 100.2)], WEB),
                                     ([record('web_search_call.completed', 100.9)], THINK)]:
                    body = payload(*batch)
                    projected = list(web_events(body))
                    self.assertNotIn('PRIVATE', repr(projected))
                    self.assertNotIn(THREAD, repr(projected))
                    conn = http.client.HTTPConnection('127.0.0.1', server.server_port, timeout=2)
                    conn.request('POST', '/v1/logs', json.dumps(body), {'Content-Type': 'application/json'})
                    with conn.getresponse() as response:
                        self.assertEqual(response.status, 200)
                        self.assertEqual(response.read(), b'{}')
                    conn.close()
                    self.assertEqual(self.frame(), frame)
            finally:
                server.shutdown()
                worker.join()

    def test_completed_batch_and_late_delivery(self):
        self.assertEqual(self.push(record('web_search_call.in_progress', 100.3),
                                   record('web_search_call.completed', 100.5)), THINK)
        self.assertEqual(self.push(record('web_search_call.searching', 100.4)), THINK)
        self.time = 105
        self.assertEqual(self.push(record('web_search_call.in_progress', 101)), THINK)
        self.assertEqual(self.push(record('web_search_call.searching', 105)), WEB)
        self.assertEqual(self.push(record('failed', 105)), THINK)

    def test_matching_session_only_and_no_revival(self):
        self.assertEqual(self.push(record('web_search_call.searching', 100.2, 'other')), THINK)
        self.assertEqual(self.push(record('web_search_call.searching', 100.2, source='codex.tool_result')), THINK)
        self.assertEqual(self.push(record('web_search_call.searching', 100.3)), WEB)
        for state in ('coding', 'waiting', 'done'):
            self.sessions.update('codex', SESSION, state)
            original = self.frame()
            self.assertEqual(self.push(record('web_search_call.searching', 101)), original)
        self.sessions.clear_source('codex')
        self.assertEqual(self.push(record('web_search_call.searching', 101)), b'SC 0\n')

    def test_overlapping_searches_and_dsh_approval(self):
        self.assertEqual(self.push(record('web_search_call.in_progress', 100.1),
                                   record('web_search_call.in_progress', 100.3),
                                   record('web_search_call.completed', 100.5)), WEB)
        self.sessions.update('dsh', 'd', 'waiting')
        self.assertEqual(self.frame(), b'SC 6\n')
        self.sessions.update('dsh', 'd', 'idle')
        self.assertEqual(self.frame(), WEB)
        self.assertEqual(self.push(record('web_search_call.completed', 100.8)), THINK)

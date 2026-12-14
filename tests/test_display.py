import hashlib
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'bridge'))
from bridge import Sessions, encode
from display import Titles, classify


class ApprovalTests(unittest.TestCase):
    def test_auto_approval_never_shows_waiting(self):
        s = Sessions()
        for phase in ('reading', 'coding', 'running', 'thinking'):
            s.update('codex', 'a', phase)
            s.update('codex', 'a', 'waiting')
            self.assertEqual(s.snapshot()[0], phase)
            s.confirm_approval(s.approval_candidates(), False)
            self.assertEqual(s.snapshot()[0], phase)

    def test_only_while_visible_and_no_stale_confirmation(self):
        s = Sessions()
        s.update('codex', 'a', 'running')
        s.update('codex', 'a', 'waiting')
        pending = s.approval_candidates()
        s.confirm_approval(pending, True)
        self.assertEqual(s.snapshot(), ('waiting', 'CODEX WAITING'))
        s.confirm_approval(pending, False)
        self.assertEqual(s.snapshot(), ('running', 'CODEX RUNNING'))
        s.update('codex', 'a', 'thinking')
        s.confirm_approval(pending, True)
        self.assertEqual(s.snapshot()[0], 'thinking')
        s.update('codex', 'a', 'done')
        s.update('codex', 'a', 'waiting')
        self.assertFalse(s.approval_candidates())
        self.assertEqual(s.snapshot()[0], 'done')


class TitleTests(unittest.TestCase):
    def test_public_titles_only(self):
        for title, phase in [('**Writing an isolated test script**', 'coding'),
                             ('正在运行命令', 'running'), ('Reading test code', 'reading'),
                             ('Checking results', 'reading'), ('Analyzing changes', 'reading'),
                             ('正在编辑脚本', 'coding'), ('Testing the plugin', 'running')]:
            self.assertEqual(classify(title)[0], phase)
        self.assertIsNone(classify('Unknown status'))
        self.assertIsNone(classify('Title about running tests'))

    def test_tail_only_no_replay_and_hook_precedence(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)
            (home / 'sessions').mkdir()
            path = home / 'sessions' / 'rollout-test-abc.jsonl'
            db = sqlite3.connect(home / 'state_5.sqlite')
            db.execute('CREATE TABLE threads(id,rollout_path,archived,updated_at)')
            db.execute('INSERT INTO threads VALUES(?,?,0,1)', ('abc', str(path)))
            db.commit(); db.close()
            def row(title, kind='Reasoning'):
                return json.dumps(dict(timestamp='2026-12-13T00:00:01.000Z', type='event_msg',
                    payload=dict(type='item_completed', item=dict(type=kind, summary_text=[title])))) + '\n'
            title = row('Writing an isolated test script')
            path.write_text(title)
            s = Sessions(wall=lambda: 1.0)
            key = hashlib.sha256(b'abc').hexdigest()
            s.update('codex', key, 'thinking')
            reader = Titles(home)
            def frame():
                return encode(s.snapshot(reader.poll(s.active_codex())))
            self.assertEqual(frame(), b'SC 1 CODEX THINKING\n')
            with path.open('a') as f:
                f.write(title[:60]); f.flush()
                self.assertEqual(frame(), b'SC 1 CODEX THINKING\n')
                f.write(title[60:]); f.flush()
                self.assertEqual(frame(), b'SC 4 CODEX CODING\n')
                f.write(row('Reading private data', 'UserMessage')); f.flush()
                self.assertEqual(frame(), b'SC 1 CODEX THINKING\n')
                f.write(row('Reviewing code')); f.flush()
                self.assertEqual(frame(), b'SC 2 CODEX REVIEWING\n')
                s.update('codex', key, 'running')
                self.assertEqual(frame(), b'SC 5 CODEX RUNNING\n')
                s.update('codex', key, 'thinking')
                self.assertEqual(frame(), b'SC 1 CODEX THINKING\n')
                s.update('codex', key, 'done')
                self.assertEqual(frame(), b'SC 7 CODEX DONE\n')
                self.assertFalse(reader.tails)

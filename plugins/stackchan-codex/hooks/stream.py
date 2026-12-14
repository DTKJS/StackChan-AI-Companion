"""Optional live JSONL adapter for `codex exec --json` or App Server notifications.

Read a live pipe, not saved transcripts. No watcher, credential or model connection.
"""
import hashlib
import json
import sys

from status import send, tool_detail


ITEMS = {
    'websearch': ('searching', 'WEBSEARCHING'),
    'filechange': ('coding', ''),
    'reasoning': ('thinking', ''),
    'agentmessage': ('thinking', 'RESPONDING'),
    'plan': ('thinking', 'PLANNING'),
    'contextcompaction': ('thinking', 'COMPACTING'),
    'imageview': ('reading', ''),
}


def item_detail(item):
    kind = str(item.get('type')).replace('_', '').lower()
    if kind == 'commandexecution':
        return tool_detail('Bash', item)
    if kind in ('mcptoolcall', 'dynamictoolcall'):
        return tool_detail(item.get('tool'), item.get('arguments'))
    return ITEMS.get(kind)


class Stream:
    def __init__(self):
        self.thread = None
        self.live = {}

    @staticmethod
    def event(thread, state, label=''):
        data = dict(source='codex', session=hashlib.sha256(thread.encode()).hexdigest(), state=state)
        if label:
            data['label'] = label
        return data

    def decode(self, record):
        if not isinstance(record, dict):
            return None
        name = str(record.get('method') or record.get('type')).replace('/', '.')
        data = record.get('params', record)
        if not isinstance(data, dict):
            return None
        if name == 'thread.started':
            self.thread = data.get('thread_id')
            return None
        thread = data.get('threadId') or data.get('thread_id') or self.thread
        if not isinstance(thread, str) or not thread:
            return None
        if name == 'turn.started':
            self.live[thread] = {}
            return self.event(thread, 'thinking')
        if name in ('turn.completed', 'turn.failed', 'turn.interrupted'):
            self.live.pop(thread, None)
            turn = data.get('turn')
            status = turn.get('status') if isinstance(turn, dict) else name.split('.')[-1]
            state = {'completed': 'done', 'failed': 'error', 'interrupted': 'idle'}.get(status)
            return self.event(thread, state) if state else None
        item = data.get('item')
        if name not in ('item.started', 'item.completed') or not isinstance(item, dict):
            return None
        key = item.get('id')
        if not isinstance(key, str) or not key:
            return None
        if name == 'item.started':
            detail = item_detail(item)
            if not detail:
                return None
            self.live.setdefault(thread, {})[key] = detail
        elif self.live.get(thread, {}).pop(key, None) is None:
            return None  # no start: never replay a completed search or edit
        pending = self.live[thread]
        return self.event(thread, *(pending[next(reversed(pending))] if pending else ('thinking', '')))


def main():
    stream = Stream()
    try:
        for raw in sys.stdin.buffer:
            try:
                send(stream.decode(json.loads(raw)))
            except (ValueError, RecursionError):
                continue
    finally:
        for thread in stream.live:
            send(stream.event(thread, 'idle'))


if __name__ == '__main__':
    main()

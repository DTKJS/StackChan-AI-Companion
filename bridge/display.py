"""On-demand local display signals. No input actions, history replay, or text logging."""
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import sqlite3
import time
from datetime import datetime


# Match the action, not words elsewhere in a title (e.g. Reading test code).
ACTIONS = (
    (r'writing|implementing|editing|patching|modifying|refactoring|fixing|creating|adding|updating|编写|撰写|编辑|修改|重构|修复|实现|添加|更新|创建', 'coding', ''),
    (r'running (?:the |a )?(?:tests?|test suite)|testing|测试|运行测试', 'running', 'TESTING'),
    (r'compiling|building|编译|构建', 'running', 'BUILDING'),
    (r'debugging|troubleshooting|调试|排错', 'running', 'DEBUGGING'),
    (r'running|executing|launching|运行|执行|启动', 'running', ''),
    (r'searching|finding|locating|looking (?:for|up)|搜索|查找|定位|检索', 'searching', ''),
    (r'reading|opening|listing|examining|inspecting|exploring|loading|读取|阅读|查看|浏览|打开|加载', 'reading', ''),
    (r'reviewing|审查|审核|复查', 'reading', 'REVIEWING'),
    (r'checking|verifying|validating|confirming|comparing|检查|验证|确认|核对|比较', 'reading', 'CHECKING'),
    (r'analy[sz]ing|investigating|evaluating|assessing|分析|调查|评估', 'reading', 'ANALYZING'),
    (r'planning|designing|规划|计划|设计', 'thinking', 'PLANNING'),
)


def classify(title):
    if not isinstance(title, str) or len(title) > 240 or '\n' in title:
        return None
    title = title.strip().strip('*').strip().casefold().removeprefix('正在')
    for pattern, state, label in ACTIONS:
        if re.match('(?:' + pattern + ')(?![a-z])', title):
            return state, label
    return None


def locate(home, session):
    # Only the local thread index, never scan unrelated session files.
    uri = (home / 'state_5.sqlite').absolute().as_uri() + '?mode=ro'
    db = sqlite3.connect(uri, uri=True, timeout=0.02)
    try:
        for thread, raw in db.execute('SELECT id, rollout_path FROM threads WHERE archived=0 ORDER BY updated_at DESC LIMIT 128'):
            if hashlib.sha256(thread.encode()).hexdigest() != session:
                continue
            path = Path(raw.removeprefix('\\\\?\\')).resolve()
            if path.is_relative_to((home / 'sessions').resolve()) and path.name.endswith('-' + thread + '.jsonl'):
                return path
    finally:
        db.close()


class Tail:
    def __init__(self, path):
        self.path = path
        self.offset = path.stat().st_size  # no history on connect
        self.detail = None
        self.seq = None

    def poll(self, seq, since):
        if self.seq != seq:
            self.seq, self.detail = seq, None
        size = self.path.stat().st_size
        if size < self.offset or size - self.offset > 2**20:
            self.offset, self.detail = size, None
        if self.offset == size:
            return self.detail
        with self.path.open('rb') as f:
            f.seek(self.offset)
            while f.tell() < size:
                raw = f.readline(size - f.tell())
                if not raw.endswith(b'\n'):
                    break
                self.offset = f.tell()
                # Select only UI summary records or activity boundaries. Do not
                # classify messages, tool arguments, outputs or raw reasoning.
                if b'"event_msg"' not in raw[:140] or b'"item_completed"' not in raw[:200]:
                    continue
                self.detail = None
                if b'"summary_text"' not in raw[:650] or len(raw) > 65536:
                    continue
                row = json.loads(raw)
                stamp = datetime.fromisoformat(row['timestamp'].replace('Z', '+00:00'))
                if round(stamp.timestamp() * 1000) < since:
                    continue
                item = row['payload']['item']
                if item.get('type') == 'Reasoning' and item.get('summary_text'):
                    self.detail = classify(item['summary_text'][-1])
        return self.detail


class Titles:
    def __init__(self, home=None):
        self.home = home or Path(os.environ.get('CODEX_HOME') or Path.home() / '.codex')
        self.tails = {}
        self.retry = {}

    def poll(self, active):
        for mapping in (self.tails, self.retry):
            for key in mapping.keys() - active.keys():
                mapping.pop(key)
        details = {}
        for key, entry in active.items():
            if entry.state != 'thinking' or entry.label or self.retry.get(key, 0) > time.monotonic():
                continue
            try:
                if key not in self.tails:
                    path = locate(self.home, key)
                    if not path:
                        self.retry[key] = time.monotonic() + 2
                        continue
                    self.tails[key] = Tail(path)
                detail = self.tails[key].poll(entry.seq, entry.last_ms)
                if detail:
                    details[entry.seq] = detail
            except (OSError, ValueError, AttributeError, TypeError, KeyError, IndexError, sqlite3.Error, RecursionError, OverflowError):
                self.tails.pop(key, None)
                self.retry[key] = time.monotonic() + 2
        return details


def _approval_call(func_name):
    if os.name != 'nt':
        return False
    root = Path(__file__).resolve().parents[1]
    if root.name == 'dsh-plugin':
        root = root.parent
    try:
        dll = ctypes.CDLL(str(root / '.build' / 'codex_approval.dll'))
        return getattr(dll, func_name)() == 1
    except (AttributeError, OSError):
        return False


def approval_visible():
    return _approval_call('approval_visible')


def agy_approval_visible():
    return _approval_call('agy_approval_visible')

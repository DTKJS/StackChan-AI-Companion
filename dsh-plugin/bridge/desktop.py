"""Windows desktop lifetime, checked only by a running StackChan bridge."""
import ctypes as ct
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import time


def source_for(path):
    path = path.replace('/', '\\').casefold()
    if path.endswith('\\deepseek harness.exe'):
        return 'dsh'
    if ('\\openai.codex_' in path and
            path.endswith(('\\app\\chatgpt.exe', '\\app\\codex.exe'))):
        return 'codex'
    if path.endswith('\\antigravity.exe'):
        return 'antigravity'
    return None


def windows_sources():
    # Restrict inspection to candidate images in this interactive session. A CLI
    # helper under app/resources, or a different user's Codex, is not an owner.
    class Entry(ct.Structure):
        _fields_ = [('size', w.DWORD), ('usage', w.DWORD), ('pid', w.DWORD),
                    ('heap', ct.c_size_t), ('module', w.DWORD), ('threads', w.DWORD),
                    ('parent', w.DWORD), ('priority', w.LONG), ('flags', w.DWORD),
                    ('name', w.WCHAR * 260)]

    k = ct.WinDLL('kernel32', use_last_error=True)
    k.CreateToolhelp32Snapshot.restype = k.OpenProcess.restype = w.HANDLE
    k.CloseHandle.argtypes = [w.HANDLE]
    k.Process32FirstW.argtypes = k.Process32NextW.argtypes = [w.HANDLE, ct.POINTER(Entry)]
    k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, ct.POINTER(w.DWORD)]
    own, other = w.DWORD(), w.DWORD()
    if not k.ProcessIdToSessionId(os.getpid(), ct.byref(own)):
        raise ct.WinError(ct.get_last_error())
    snap = k.CreateToolhelp32Snapshot(2, 0)  # TH32CS_SNAPPROCESS
    if snap == w.HANDLE(-1).value:
        raise ct.WinError(ct.get_last_error())
    sources = set()
    try:
        entry = Entry(size=ct.sizeof(Entry))
        more = k.Process32FirstW(snap, ct.byref(entry))
        while more:
            if (entry.name.casefold() in ('deepseek harness.exe', 'chatgpt.exe', 'codex.exe', 'antigravity.exe')
                    and k.ProcessIdToSessionId(entry.pid, ct.byref(other)) and own.value == other.value):
                handle = k.OpenProcess(0x1000, False, entry.pid)  # QUERY_LIMITED_INFORMATION
                if handle:
                    try:
                        path, size = ct.create_unicode_buffer(1024), w.DWORD(1024)
                        if k.QueryFullProcessImageNameW(handle, 0, path, ct.byref(size)):
                            source = source_for(path.value)
                            if source:
                                sources.add(source)
                                if len(sources) == 3:
                                    break
                    finally:
                        k.CloseHandle(handle)
            more = k.Process32NextW(snap, ct.byref(entry))
    finally:
        k.CloseHandle(snap)
    return sources


class DesktopLifetime:
    def __init__(self, detect=windows_sources, clock=time.monotonic):
        self.detect, self.clock = detect, clock
        self.previous = set()
        self.next_poll = 0
        self.last_seen = clock()

    def active(self, sessions):
        now = self.clock()
        if now < self.next_poll:
            return True
        self.next_poll = now + 1
        try:
            owners = self.detect()
        except OSError:
            return now - self.last_seen < 5
        for source in self.previous - owners:
            sessions.clear_source(source)
        self.previous = owners
        if owners:
            self.last_seen = now
        # Startup/relaunch grace; no separate watcher survives the bridge.
        return bool(owners) or now - self.last_seen < 3


def _config():
    try:
        data = json.loads((Path.home() / '.dsh' / 'stackchan-status.json').read_text(encoding='utf-8-sig'))
    except FileNotFoundError:
        data = {}
    return data


def bluetooth_address():
    return os.getenv('STACKCHAN_BLE_ADDRESS', _config().get('bleAddress'))


def settings():
    data = _config()
    port = os.getenv('STACKCHAN_COM_PORT', data.get('comPort', 'COM3'))
    transport = os.getenv('STACKCHAN_TRANSPORT', data.get('transport', 'serial'))
    http = int(os.getenv('STACKCHAN_BRIDGE_PORT', data.get('bridgePort', 47653)))
    return port, transport, http

"""Select the active DSH, Codex, or Antigravity session and drive one StackChan."""
import argparse
from datetime import datetime
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from threading import Event, Lock, Thread
from typing import NamedTuple
import time

from events import CODES, HOST, PATH, PORT, SOURCES, post

PRIORITY = ("waiting", "error", "running", "coding", "searching", "reading", "thinking", "other", "done", "idle")
TTL = {state: 4 * 3600 for state in CODES if state not in ("idle", "done", "error")}
TTL.update({"done": 8, "error": 20})
DEMO_SESSION = "stackchan-demo"


# Codex exports one in_progress and one searching marker for the same call.
# Only matching live hooks may be refined. No transcript or tool arguments are used.
WEB_EVENTS = {
    'response.web_search_call.in_progress': 'start',
    'response.web_search_call.searching': 'search',
    'response.web_search_call.completed': 'end',
    'response.web_search_call.failed': 'end',
    'response.completed': 'reset', 'response.failed': 'reset',
    'response.incomplete': 'reset', 'response.cancelled': 'reset',
}


def web_events(payload):
    """Project OTLP/HTTP JSON to timestamp, hashed session and a fixed marker."""
    for resource in payload.get('resourceLogs', []):
        for scope in resource.get('scopeLogs', []):
            for record in scope.get('logRecords', []):
                attrs = {a['key']: a['value'].get('stringValue') for a in record.get('attributes', [])
                         if a.get('key') in ('event.name', 'event.kind', 'conversation.id', 'event.timestamp')}
                if attrs.get('event.name') not in ('codex.sse_event', 'codex.websocket_event'):
                    continue
                marker = WEB_EVENTS.get(attrs.get('event.kind'))
                session = attrs.get('conversation.id')
                stamp = attrs.get('event.timestamp')
                if not marker or not isinstance(session, str) or not session or not isinstance(stamp, str):
                    continue
                try:
                    dt = datetime.fromisoformat(stamp.replace('Z', '+00:00'))
                    if dt.tzinfo is not None:
                        yield round(dt.timestamp() * 1000), hashlib.sha256(session.encode()).hexdigest(), marker
                except (ValueError, OSError, OverflowError):
                    continue


class Activity(NamedTuple):
    state: str
    label: str
    deadline: float
    seq: int
    last_ms: int = 0
    searches: int = 0
    check: bool = False
    visible: bool = False


class Sessions:
    def __init__(self, clock=time.monotonic, wall=time.time):
        self.wall = wall
        self.clock = clock
        self.entries = {source: {} for source in SOURCES}
        self.changed = Event()
        self.approval_check = Event()
        self.sequence = 0
        self.lock = Lock()

    def update(self, source, session, state, label=""):
        with self.lock:
            entries = self.entries[source]
            if source == 'codex' and state == 'waiting':
                # 0.2.x calls this for automatic review too. Preserve the actual
                # tool until a visible human decision is independently confirmed.
                old = entries.get(session)
                if old and old.state not in ('done', 'error') and old.deadline > self.clock():
                    entries[session] = old._replace(check=True)
                    self.approval_check.set()
                return
            if state == "idle":
                # Codex CLI sends SessionEnd immediately after Stop. Preserve the
                # terminal indication until its original deadline, not another 8s.
                if source == "codex" and session in entries and entries[session].state in ("done", "error"):
                    return
                entries.pop(session, None)
            else:
                if session not in entries and len(entries) >= 512:
                    entries.pop(min(entries, key=lambda key: entries[key].deadline))
                self.sequence += 1  # monotonic even when two events share a clock tick
                now = self.clock()
                entries[session] = Activity(state, label, now + TTL[state], self.sequence,
                                            int(self.wall() * 1000))
                if source == "antigravity" and state not in ("done", "error", "waiting"):
                    self.approval_check.set()
            self.changed.set()

    def approval_candidates(self):
        with self.lock:
            self.approval_check.clear()
            return {e.seq for e in self.entries['codex'].values() if e.check and e.deadline > self.clock()}

    def agy_approval_candidates(self):
        with self.lock:
            now = self.clock()
            return {e.seq for e in self.entries['antigravity'].values()
                    if e.state not in ('done', 'error', 'idle', 'waiting') and e.deadline > now}

    def confirm_approval(self, candidates, visible):
        with self.lock:
            # Ignore results from a probe which raced PostToolUse or Stop.
            for key, entry in self.entries['codex'].items():
                if entry.check and entry.seq in candidates and entry.visible != visible:
                    self.entries['codex'][key] = entry._replace(visible=visible)
                    self.changed.set()

    def confirm_agy_approval(self, candidates, visible):
        with self.lock:
            for key, entry in self.entries['antigravity'].items():
                if entry.seq in candidates and entry.visible != visible:
                    self.entries['antigravity'][key] = entry._replace(visible=visible)
                    self.changed.set()

    def active_codex(self):
        with self.lock:
            return {k: e for k, e in self.entries['codex'].items()
                    if e.state not in ('done', 'error') and e.deadline > self.clock()}

    def web_batch(self, events):
        # One batch is atomic: if a short search has already ended, don't play it back.
        with self.lock:
            now_ms = int(self.wall() * 1000)
            entries = self.entries['codex']
            for ms, session, marker in events:
                entry = entries.get(session)
                if (not entry or entry.state != 'thinking' or entry.label or entry.deadline <= self.clock()
                        or ms < entry.last_ms or ms > now_ms + 1000):
                    continue
                if marker in ('start', 'search') and now_ms - ms > 2000:
                    continue  # stale exporter retry, not a live search
                depth = entry.searches
                if marker == 'start':
                    depth += 1
                elif marker == 'search':
                    depth = max(1, depth)
                elif marker == 'end':
                    depth = max(0, depth - 1)
                else:
                    depth = 0
                entries[session] = entry._replace(last_ms=ms, searches=depth)
                if bool(depth) != bool(entry.searches):
                    self.changed.set()

    def clear_source(self, source):
        with self.lock:
            self.entries[source].clear()
            self.changed.set()

    def snapshot(self, details=None):
        with self.lock:
            self.changed.clear()
            now = self.clock()
            choices = []
            for source, entries in self.entries.items():
                live = []
                for session, activity in list(entries.items()):
                    if activity.deadline <= now:
                        del entries[session]
                    elif source == "dsh" and session == DEMO_SESSION:
                        return activity.state, activity.label
                    else:
                        if activity.visible:
                            activity = activity._replace(state='waiting', label='')
                        elif activity.searches:
                            activity = activity._replace(state='searching', label='WEBSEARCHING')
                        elif details and activity.seq in details and activity.state == 'thinking':
                            phase, detail = details[activity.seq]
                            activity = activity._replace(state=phase, label=detail)
                        live.append(activity)
                if not live:
                    continue
                # Preserve session priority within each agent. Between agents, a
                # pending decision wins, then active work, then terminal feedback.
                selected = min(live, key=lambda item: (PRIORITY.index(item.state), -item.seq))
                state, label, seq = selected.state, selected.label, selected.seq
                rank = 3 if state == "waiting" else 1 if state in ("done", "error") else 2
                if source == "codex":
                    # Only fixed details may leave the PC, never raw tool input.
                    if (state, label) not in {('searching', 'WEBSEARCHING'), ('thinking', 'RESPONDING'),
                                              ('thinking', 'COMPACTING'), ('thinking', 'PLANNING'),
                                              ('reading', 'CHECKING'), ('reading', 'REVIEWING'),
                                              ('reading', 'ANALYZING'), ('running', 'DEBUGGING'),
                                              ('running', 'TESTING'), ('running', 'BUILDING')}:
                        label = state.upper()
                    label = 'CODEX ' + label
                elif source == "antigravity":
                    label = 'AGY ' + (label if label else state.upper())
                choices.append((rank, seq, state, label))
            return max(choices)[2:] if choices else ("idle", "")


def encode(states):
    state, label = states
    suffix = f" {label}" if label else ""
    return f"SC {CODES[state]}{suffix}\n".encode("ascii")


def checked_event(data):
    if not isinstance(data, dict) or not {"source", "session", "state"} <= data.keys() \
            or not data.keys() <= {"source", "session", "state", "label"}:
        raise ValueError("expected source, session, state and an optional label")
    source, session, state = (data[key] for key in ("source", "session", "state"))
    label = data.get("label", "")
    if (source not in SOURCES or not isinstance(session, str) or not 1 <= len(session) <= 160
            or not isinstance(state, str) or state not in CODES
            or not isinstance(label, str) or len(label) > 15
            or any(not 0x20 <= ord(char) <= 0x7E for char in label)):
        raise ValueError("invalid event")
    return source, session, state, label


def listen(port, sessions):
    class Handler(BaseHTTPRequestHandler):
        def setup(self):
            self.request.settimeout(1)
            super().setup()

        def do_POST(self):
            if self.headers.get("Host") != f"{HOST}:{self.server.server_port}" or "Origin" in self.headers:
                self.send_error(403)
                return
            telemetry = self.path == '/v1/logs'
            if not telemetry and self.path != PATH:
                self.send_error(404)
                return
            if self.headers.get_content_type() != "application/json":
                self.send_error(415)
                return
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if not 0 < length <= (2 * 1024 * 1024 if telemetry else 2048):
                    raise ValueError("invalid length")
                data = json.loads(self.rfile.read(length))
                if telemetry:
                    # Never log, persist, forward or echo the OTLP request body.
                    events = sorted(web_events(data), key=lambda event: event[0])
                else:
                    event = checked_event(data)
            except (ValueError, OSError, TypeError, KeyError, AttributeError, RecursionError):
                self.send_error(400)
                return
            if telemetry:
                sessions.web_batch(events)
                self.send_response(200)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', '2')
                self.end_headers()
                self.wfile.write(b'{}')
                return
            sessions.update(*event)
            self.send_response(204)
            self.end_headers()

        def log_message(self, *_):
            pass

    # A simultaneous launch must lose the bind race before touching COM3.
    class LocalServer(ThreadingHTTPServer):
        allow_reuse_address = False

    return LocalServer((HOST, port), Handler)


def pump(usb, stop):
    """Drain device output so its USB transmit buffer cannot stall the firmware.

    The firmware prints boot/pool diagnostics and a one-second RUN line; a bridge
    that only writes would eventually block the device once that buffer fills.
    """
    last = None
    while not stop.is_set():
        try:
            raw = usb.readline()
        except (OSError, Exception):
            return
        if not raw:
            continue
        text = raw.decode("utf-8", "replace").rstrip()
        if text.startswith("RUN"):
            key = text[text.find("clip="):]
            if key == last:
                continue
            last = key
        print(f"device: {text}", flush=True)


class MidiLink:
    """Sends the ASCII frame to the device over USB-MIDI (Control Change data bytes).

    The composite device exposes the microphone and the MIDI port on one USB plug, so
    this replaces the serial transport entirely when the merged firmware is running.
    """

    def __init__(self, name=None):
        import mido
        names = mido.get_output_names()
        if name is None:
            candidates = [n for n in names if "StackChan" in n]
            if not candidates:
                raise OSError(f"no StackChan MIDI output; ports: {names}")
            target = candidates[0]
        else:
            matches = [n for n in names if name in n]
            if not matches:
                raise OSError(f"no MIDI output matching {name!r}; ports: {names}")
            target = matches[0]
        self._mido = mido
        self.out = mido.open_output(target)
        print(f"MIDI output: {target}", flush=True)

    def write(self, data):
        for byte in data:
            if byte == 10 or 32 <= byte < 127:
                self.out.send(self._mido.Message("control_change", channel=0,
                                                 control=0x10, value=byte))

    def close(self):
        try:
            self.out.close()
        except Exception:
            pass


def watch_approval(sessions, shutdown):
    from display import agy_approval_visible, approval_visible
    # Never block serial output while Windows queries the accessibility tree.
    while not shutdown.is_set():
        pending = sessions.approval_candidates()
        if pending:
            sessions.confirm_approval(pending, approval_visible())
        agy_pending = sessions.agy_approval_candidates()
        if agy_pending:
            sessions.confirm_agy_approval(agy_pending, agy_approval_visible())
        sessions.approval_check.wait(0.45 if (pending or agy_pending) else None)


def run(port, preview, midi=None, bridge_port=PORT, lifetime=None, ble_address=None):
    fallback = None
    if ble_address and not preview and midi is None:
        from ble_transport import Fallback
        fallback = Fallback(ble_address)
    if not preview and not (fallback and not port):
        try:
            import serial
        except ImportError:
            raise SystemExit("Install pyserial first: python -m pip install -r bridge/requirements.txt")
    from display import Titles
    titles = Titles() if lifetime is not None and not preview else None
    shutdown = Event()
    next_heartbeat = 0
    sessions = Sessions()
    usb = None
    stop = Event()
    previous = None
    last_error = None
    with listen(bridge_port, sessions) as server:
        Thread(target=server.serve_forever, daemon=True).start()
        if titles:
            Thread(target=watch_approval, args=(sessions, shutdown), daemon=True).start()
        target = 'preview' if preview else (f'{port} + BLE' if port else 'BLE') if fallback else port
        print(f"Listening on {HOST}:{bridge_port} | {target}", flush=True)
        try:
            while lifetime is None or lifetime.active(sessions):
                active = sessions.active_codex() if titles else {}
                states = sessions.snapshot(titles.poll(active) if titles else None)
                interval = 0.2 if any(e.state == 'thinking' for e in active.values()) else 1
                if states == previous and time.monotonic() < next_heartbeat:
                    sessions.changed.wait(min(interval, max(0, next_heartbeat - time.monotonic())))
                    continue
                next_heartbeat = time.monotonic() + 1
                if states != previous:
                    print(f"StackChan: {states[0]:9} {states[1]}", flush=True)
                    previous = states
                if fallback and not port:
                    fallback.write(encode(states))
                elif not preview:
                    try:
                        if usb is None:
                            if midi is not None:
                                usb = MidiLink(midi or None)
                            else:
                                usb = serial.Serial(baudrate=115200, timeout=0.2, write_timeout=0.5)
                                usb.port = port
                                usb.dtr, usb.rts = False, False   # DTR/RTS map to reset+strap on the S3 USB-Serial/JTAG port
                                usb.open()
                                stop = Event()
                                Thread(target=pump, args=(usb, stop), daemon=True).start()
                        usb.write(encode(states))
                        if fallback:
                            fallback.pause()
                        if last_error is not None:
                            print(f"USB connected: {port}", flush=True)
                        last_error = None
                    except (OSError, serial.SerialException) as error:
                        if str(error) != last_error:
                            print(f"USB unavailable; retrying: {error}", flush=True)
                            last_error = str(error)
                        if usb is not None:
                            stop.set()
                            try:
                                usb.close()
                            except OSError:
                                pass
                            usb = None
                        if fallback:
                            fallback.write(encode(states))
                # Wake on a switch or a short tool call; still send a 1 Hz heartbeat.
                if preview or usb is not None or fallback:
                    sessions.changed.wait(interval)
                else:
                    time.sleep(1)
        finally:
            shutdown.set()
            sessions.approval_check.set()
            server.shutdown()
            if fallback:
                fallback.close()
            stop.set()
            if usb is not None:
                usb.close()


def demo(bridge_port=PORT):
    sequence = ("reading", "running", "searching", "waiting", "coding", "thinking",
                "done", "error", "idle")
    try:
        for state in sequence:
            post("dsh", DEMO_SESSION, state, port=bridge_port)
            time.sleep(2)
    finally:
        try:
            post("dsh", DEMO_SESSION, "idle", port=bridge_port)
        except OSError:
            pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bridge-port", type=int, default=PORT)
    parser.add_argument("--desktop", action="store_true", help="exit when all three supported desktop apps close")
    parser.add_argument('--ble', metavar='ADDRESS', help='paired BLE address; combine with --port to prefer USB')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--port", help="StackChan USB CDC COM port, e.g. COM6")
    mode.add_argument("--midi", nargs="?", const="", help="send over USB-MIDI instead (optional port name)")
    mode.add_argument("--preview", action="store_true", help="show states in the terminal without hardware")
    mode.add_argument("--demo", action="store_true", help="send sample states to a running bridge")
    args = parser.parse_args()
    try:
        lifetime = None
        if args.ble and (args.preview or args.demo or args.midi is not None):
            parser.error('--ble only supports --port or standalone use')
        if args.desktop:
            import sys
            from pathlib import Path
            from desktop import DesktopLifetime, settings
            lifetime = DesktopLifetime()
            if not args.preview and not args.demo and not args.ble and args.midi is None:
                # DSH supplies --port, whereas the Codex task uses --desktop alone.
                port, transport, http = settings()
                if not args.port:
                    args.port, args.bridge_port = port, http
                    if transport == 'midi':
                        args.midi = ''
                if transport in ('ble', 'auto'):
                    from desktop import bluetooth_address
                    args.ble = bluetooth_address()
                    if transport == 'ble' and args.ble:
                        args.port = None
            root = Path(__file__).resolve().parents[1]
            roots = [root, root.parent] if root.name == 'dsh-plugin' else [root]
            for root in roots:
                deps = root / '.build' / 'python'
                if (deps / 'serial').is_dir():
                    sys.path.insert(0, str(deps))
                    break
        if args.demo:
            demo(args.bridge_port)
        elif args.port or args.preview or args.midi is not None or args.ble:
            run(args.port, args.preview, args.midi, args.bridge_port, lifetime, args.ble)
        else:
            parser.error('select --port, --ble, --midi, --desktop, --preview or --demo')
    except KeyboardInterrupt:
        pass
    except OSError as error:
        import errno
        if args.desktop and error.errno == errno.EADDRINUSE:
            raise SystemExit(0)  # another agent already owns the bridge
        raise SystemExit(str(error))

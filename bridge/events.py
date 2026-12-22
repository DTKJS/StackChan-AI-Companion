"""Local status protocol shared by the bridge and local agent adapters."""
import http.client
import json

HOST = "127.0.0.1"
PORT = 47653
PATH = "/event"
SOURCES = ("dsh", "codex", "antigravity")
STATES = ("idle", "thinking", "reading", "searching", "coding", "running", "waiting", "done", "error", "other")
CODES = {state: i for i, state in enumerate(STATES)}


def post(source, session, state, *, port=PORT):
    conn = http.client.HTTPConnection(HOST, port, timeout=0.35)
    try:
        body = json.dumps(dict(source=source, session=session, state=state))
        conn.request("POST", PATH, body, {"Content-Type": "application/json"})
        with conn.getresponse() as response:
            if response.status != 204:
                raise OSError(f"Bridge returned HTTP {response.status}")
    finally:
        conn.close()

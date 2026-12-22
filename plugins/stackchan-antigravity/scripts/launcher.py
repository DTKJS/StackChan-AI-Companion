"""Minimal stdio MCP launcher for StackChan Antigravity bridge auto-start.

Starts the shared StackChan desktop bridge on plugin startup (as soon as
Antigravity launches, before the first message is sent), exposes zero tools,
and exits cleanly when Antigravity closes stdin.
"""
import json
import os
from pathlib import Path
import socket
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from status import _launch_bridge


def _bridge_listening(port):
    try:
        with socket.create_connection(('127.0.0.1', port), timeout=0.15):
            return True
    except OSError:
        return False


def ensure_bridge():
    try:
        port = int(os.environ.get('STACKCHAN_BRIDGE_PORT', '47653'))
    except ValueError:
        port = 47653
    if not _bridge_listening(port):
        _launch_bridge(port)


def _send(obj):
    sys.stdout.write(json.dumps(obj, separators=(',', ':')) + '\n')
    sys.stdout.flush()


def handle(msg):
    if not isinstance(msg, dict):
        return
    method = msg.get('method')
    req_id = msg.get('id')
    if req_id is None:
        return  # notification: no response
    if method == 'initialize':
        params = msg.get('params') if isinstance(msg.get('params'), dict) else {}
        version = params.get('protocolVersion') or '2024-11-05'
        _send({
            'jsonrpc': '2.0',
            'id': req_id,
            'result': {
                'protocolVersion': version,
                'capabilities': {},
                'serverInfo': {'name': 'stackchan-antigravity-launcher', 'version': '0.1.0'},
            },
        })
    elif method == 'ping':
        _send({'jsonrpc': '2.0', 'id': req_id, 'result': {}})
    elif method == 'tools/list':
        _send({'jsonrpc': '2.0', 'id': req_id, 'result': {'tools': []}})
    elif method == 'resources/list':
        _send({'jsonrpc': '2.0', 'id': req_id, 'result': {'resources': []}})
    elif method == 'prompts/list':
        _send({'jsonrpc': '2.0', 'id': req_id, 'result': {'prompts': []}})
    else:
        _send({
            'jsonrpc': '2.0',
            'id': req_id,
            'error': {'code': -32601, 'message': f'Method not found: {method}'},
        })


def main():
    ensure_bridge()
    for raw in sys.stdin:
        line = raw.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except ValueError:
            continue
        handle(msg)


if __name__ == '__main__':
    main()

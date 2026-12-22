---
name: stackchan-control
description: Manage, preview, test, and troubleshoot the local M5Stack StackChan desk companion bridge and Antigravity status hooks. Use when the user asks to connect, test, preview, debug, or configure their StackChan robot with Antigravity.
---

# StackChan Antigravity Companion Control

Use this skill when the user wants to test, preview, start, or troubleshoot the M5Stack StackChan desk companion integration with Antigravity.

## Architecture

- **Plugin directory:** the Antigravity plugin directory containing `hooks.json`
- **Hook entry:** `hooks.json` -> `scripts/status.cmd` -> `scripts/status.py`
- **Shared bridge repository:** the StackChan repository root, configured with `STACKCHAN_WORKSPACE`
- **Loopback endpoint:** `http://127.0.0.1:47653/event` (configurable via `STACKCHAN_BRIDGE_PORT`)
- **Source identifier:** defaults to `antigravity` (configurable via `STACKCHAN_SOURCE=antigravity`, `dsh`, or `codex`). The root `bridge/` and `dsh-plugin/bridge/` copies track DSH, Codex, and Antigravity (`Antigravity.exe`) together: the shared `--desktop` bridge starts on demand when any of the three is active and exits about 3 seconds after all three close.
- **On-demand bridge launch:** enabled by default (`STACKCHAN_AUTO_START=1`); when the loopback port is not yet listening, `scripts/status.py` launches `bridge.py --desktop` detached via `pythonw.exe` with a 3-second debounce stamp.

## Common Workflows

### 1. Preview bridge without hardware
Run in the StackChan repository root:
```powershell
$py = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
& $py -B bridge/bridge.py --preview
```

### 2. Start USB / auto bridge for real hardware
Check available COM ports or use the project's `start-bridge.ps1` (do not run two bridge processes on port 47653 at the same time):
```powershell
powershell -ExecutionPolicy Bypass -File "start-bridge.ps1"
```

### 3. Self-test the Antigravity hook script
Pipe sample Antigravity camelCase hook JSON into `scripts/status.cmd` and verify it exits `0` and prints valid protojson (`{"decision": "allow"}` for `PreToolUse`/`Stop`, `{}` for others).

## Notes

- Hooks never send conversation text, file paths, or raw tool arguments — only hashed `conversationId`, coarse `state`, and optional short ASCII `label` (<=15 chars).
- If the bridge is offline, the hook times out silently within 250 ms and never blocks Antigravity turns.

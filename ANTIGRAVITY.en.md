# Antigravity plugin

`stackchan-antigravity` mirrors Antigravity lifecycle events to an M5Stack StackChan. It shares one local bridge with DSH and Codex. It sends only the source, a hashed session ID, fixed state names, and short labels; prompts, file contents, and raw tool arguments are never sent.

## Installation

1. **Check your hardware.** The robot should run this project’s Neon BLE + HUD firmware. Installing the plugin alone does not require flashing.
2. Copy or link `plugins/stackchan-antigravity/` into Antigravity’s plugin directory.
3. Set the repository root as a Windows user environment variable:

```powershell
[Environment]::SetEnvironmentVariable('STACKCHAN_WORKSPACE', 'D:\StackChan-AI-Companion', 'User')
```

You can set `STACKCHAN_BRIDGE_SCRIPT` instead and point it directly to `bridge/bridge.py`. Do not commit either variable with a real local path; replace the example with your own path.

4. Install bridge dependencies from the repository root:

```powershell
python -m pip install -r bridge/requirements.txt
```

For BLE, also install `bridge/requirements-ble.txt`. Restart Antigravity. The plugin starts the shared bridge on the first lifecycle event; the zero-tool launcher can also start it as Antigravity opens.

## State mapping

| Antigravity activity | StackChan state |
|---|---|
| Planning or updating steps | `THINKING / PLANNING` |
| Reading files, directories, or terminals | `READING` |
| Analyzing a file or page | `READING / ANALYZING` |
| Web or marketplace search | `SEARCHING / WEBSEARCHING` |
| Editing or writing files | `CODING` |
| Test, build, or debug commands | `RUNNING / TESTING`, `BUILDING`, `DEBUGGING` |
| User question or required input | `WAITING` |
| Normal completion, error, or cancellation | `DONE`, `ERROR`, `IDLE` |

The main bubble uses the `AGY` prefix and the detail page shows `ANTIGRAVITY`. The bridge stays alive while any of the three apps is running, then releases USB or BLE and exits about three seconds after all three have closed.

## Configuration variables

- `STACKCHAN_WORKSPACE`: repository root used to find `bridge/bridge.py`.
- `STACKCHAN_BRIDGE_SCRIPT`: full bridge-script path; takes precedence over `STACKCHAN_WORKSPACE`.
- `STACKCHAN_BRIDGE_PORT`: default `47653`.
- `STACKCHAN_AUTO_START`: default `1`; set it to `0` to disable on-demand startup.
- `STACKCHAN_SOURCE`: default `antigravity`; normally leave it unchanged.

The historical `v2026.12.15` release does not contain this plugin. Get `plugins/stackchan-antigravity/` from the current GitHub repository.

# Optional Codex events and privacy

[简体中文](OPTIONAL-EVENTS.md) · **English**

Neither USB nor Bluetooth requires telemetry. The two optional inputs below can supply activity details that hooks do not provide. They work independently. If the default display meets your needs, leave these options off.

## Default sources

- The plugin sends a source, a SHA-256 hash of the session ID, a basic state, and an optional fixed label to the local `/event` endpoint. Tool arguments are classified locally and are not sent in this request.
- The desktop bridge opens the local `state_5.sqlite` index read-only to locate the matching session. It checks only events appended after tracking begins. Activity summary titles help identify analysis, checking, and review. A delayed or missing title cannot establish that a file was modified.
- After a permission request, the Windows helper checks for visible, enabled approval controls. It never clicks buttons or changes permissions. When multiple sessions are awaiting approval, a window-level check cannot attribute the controls to a specific session.

## Optional: detect built-in web search

Hooks can identify ordinary web search tools. For built-in searches without a tool call, the bridge can receive OTLP/HTTP JSON events on the same port at `/v1/logs`. It can refine a matching session’s plain `THINKING` state to `WEBSEARCHING`. A search that has already ended in the same batch is not replayed.

> **Consider the scope of the data.** This configuration may affect all Codex clients that share it. Even with the logging options below disabled, exported data may include command arguments, account details, or model metadata. The loopback endpoint does not authenticate callers. Enable this only on a trusted computer after verifying that the bridge owns the port and that you accept the data involved. Do not send these events to a remote address or overwrite an existing telemetry configuration.

The following is an example from this integration, not a universal default. Check which keys your Codex version supports, back up `~/.codex/config.toml`, and look for an existing `[otel]` section or duplicate keys before adding anything. Match the port to your bridge.

```toml
[otel]
log_user_prompt = false
log_agent_responses = false
log_sse_deltas = false
log_guardian_assessments = false
tool_result = { max_bytes = 0 }
exporter = { otlp-http = { endpoint = "http://127.0.0.1:47653/v1/logs", protocol = "json", headers = {} } }
```

Quit and reopen Codex after editing. To disable the export, remove only the settings you added or restore your backup, then restart the app. The bridge does not store raw telemetry requests or forward them to the robot.

## Optional: read a live JSONL stream

`plugins/stackchan-codex/hooks/stream.py` reads live events from standard input and exits when the stream ends. It does not attach to an existing desktop session. The following command starts **a new CLI task** and pipes its JSONL output to the local adapter. Run it from the repository or Codex package root with the bridge running and `python` available.

```powershell
codex exec --json "List files in the current directory." | python -B plugins/stackchan-codex/hooks/stream.py
```

For App Server, an already connected client can forward `turn/started`, `item/started`, `item/completed`, and `turn/completed`. Explicit start events allow the adapter to show `RESPONDING` or `WEBSEARCHING`. A completion event alone does not trigger a replay.

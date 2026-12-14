# Codex · 可选活动来源

常规安装无需本页配置。以下示例来自本地集成环境；请先核对本机版本。

### 桌面内置搜索（可选，0.2.0 和 0.3.0 均可）

DSH 订阅 `session/event`，Codex 使用插件钩子加本机 OTLP/HTTP JSON。桥接在同一个回环地址和端口接收 `/event` 和 `/v1/logs`，不启动额外进程，不依赖历史记录。收到 `response.web_search_call.in_progress` 或 `.searching` 后显示 `WEBSEARCHING`，收到 `.completed` 或请求终止后撤销。仅作用于已有插件会话的 `THINKING` 状态，不会用迟到的记录覆盖工具、审批或终态。默认导出有批次延迟；同批内已经结束的搜索不补播。

**隐私与启用范围：** 该选项会影响共用此配置的 Codex 客户端，不限于当前会话。即使禁用问题、回复、增量和工具输出，导出包仍可能带有命令参数、账号或模型等元数据。不要指向远程地址。只有在信任本机、确认端口由桥接占用且接受这一范围时才启用。桥接只将事件名、类型、时间戳和哈希后的会话 ID 用于判定，不记录原始请求，USB 只发送固定状态。若已使用其他 OTLP 收集器，请勿覆盖。未配置时保持原有钩子行为。

备份 `~/.codex/config.toml`，检查是否已有 `[otel]` 或同名键。若没有，以下为本机 47653 端口的可选配置；更改后完全退出并重开 Codex。取消时移除本段并重启，不需要刷机或调整钩子信任。

```toml
[otel]
log_user_prompt = false
log_agent_responses = false
log_sse_deltas = false
log_guardian_assessments = false
tool_result = { max_bytes = 0 }
exporter = { otlp-http = { endpoint = "http://127.0.0.1:47653/v1/logs", protocol = "json", headers = {} } }
```

### 直接实时任务流（独立可选方案）

有实时事件流时，可选用 `plugins/stackchan-codex/hooks/stream.py`。它读取标准输入中的实时 JSONL，只发送固定状态；输入结束即退出，不会自动接管桌面应用。桥接已运行时，CLI 的一次性用法如下（不将命令结果打印回终端）：

```powershell
$py = "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
codex exec --json "列出当前目录的文件" | & $py -B plugins/stackchan-codex/hooks/stream.py
```

接入 App Server 时由已有客户端转发 `item/started`、`item/completed`、`turn/started` 和 `turn/completed` 通知，不能用另一台独立 App Server 代替原会话。只有完成通知的活动不补播。


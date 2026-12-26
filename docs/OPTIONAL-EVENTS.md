# Codex 可选事件与隐私说明

**简体中文** · [English](OPTIONAL-EVENTS.en.md)

正常使用 USB 或蓝牙不需要配置遥测。以下功能用于补充插件钩子未提供的活动信息，彼此独立。如果现有状态显示已满足需求，请保留默认设置。

## 默认状态来源

- 插件通过本机 `/event` 上报来源、会话 ID 的 SHA-256 哈希、基础状态和可选的固定标签。工具参数只在本地用于判断任务类型，不随该请求发送。
- 桌面桥接以只读方式查询本机 `state_5.sqlite`，定位匹配会话的活动记录。它只检查开始跟踪后新追加的事件，利用活动摘要标题区分分析、检查、审阅等操作。标题可能有延迟或缺失，不能证明文件已被修改。
- 收到权限请求后，Windows 辅助组件检查可见且可用的审批选项。它不会点击按钮或更改权限。同时存在多个待审批会话时，窗口级检查不能确定按钮具体属于哪个会话。

## 可选：识别 Codex 内置网页搜索

普通网页检索工具可由钩子识别。对于没有工具调用事件的内置搜索，桥接还可在同一端口通过 `/v1/logs` 接收 OTLP/HTTP JSON 事件，仅对匹配会话的普通 `THINKING` 状态补充 `WEBSEARCHING`。同批事件中已结束的搜索不会补播。

> **请注意数据范围。** 这项配置可能影响共用该配置的所有 Codex 客户端。即使关闭下列内容记录，导出数据仍可能包含命令参数、账号或模型等元数据。回环端口不提供身份认证。仅在信任本机、确认端口由桥接程序占用并接受这一数据范围时启用。请勿将数据发送至远程地址，也不要覆盖已有的遥测配置。

以下为本项目的可选示例，并非通用默认值。请核对本机 Codex 版本支持的配置项，备份 `~/.codex/config.toml`，检查是否已有 `[otel]` 或重复键，再决定是否添加。端口必须与桥接一致。

```toml
[otel]
log_user_prompt = false
log_agent_responses = false
log_sse_deltas = false
log_guardian_assessments = false
tool_result = { max_bytes = 0 }
exporter = { otlp-http = { endpoint = "http://127.0.0.1:47653/v1/logs", protocol = "json", headers = {} } }
```

修改后请完全退出并重新打开 Codex。若需停用，请仅移除自己添加的配置或恢复备份，再重启应用。桥接不会保存原始遥测请求，也不会将其发送给机器人。

## 可选：读取实时 JSONL 事件流

`plugins/stackchan-codex/hooks/stream.py` 从标准输入读取实时事件，输入结束后退出。它不会接管已打开的桌面会话。以下命令会发起**新的 CLI 任务**，并把该任务的 JSONL 输出交给本机脚本。请在仓库或 Codex 包根目录运行，确保桥接已启动且 `python` 可用。

```powershell
codex exec --json "List files in the current directory." | python -B plugins/stackchan-codex/hooks/stream.py
```

使用 App Server 时，可由已连接的客户端转发 `turn/started`、`item/started`、`item/completed` 和 `turn/completed`。有明确开始事件时，回复和搜索可分别显示 `RESPONDING` 和 `WEBSEARCHING`。仅有完成事件时不会回放已结束的动作。

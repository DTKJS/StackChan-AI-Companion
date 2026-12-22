# StackChan Antigravity Status (`stackchan-antigravity`)

为 Antigravity 编写的本地 M5Stack StackChan 桌面状态联动插件，复用仓库中的共享本机回环桥接（`127.0.0.1:47653/event`）。

## 安装

1. 将 `plugins/stackchan-antigravity/` 复制或链接到 Antigravity 的插件目录。
2. 设置 `STACKCHAN_WORKSPACE` 为本仓库根目录，或直接设置 `STACKCHAN_BRIDGE_SCRIPT` 为 `bridge/bridge.py` 的完整路径。插件不会假设任何固定用户名或磁盘路径。
3. 确认桥接依赖已安装：`python -m pip install -r bridge/requirements.txt`。使用 BLE 时再安装 `bridge/requirements-ble.txt`。
4. 重启 Antigravity，先用 `SessionStart` 或 `PreToolUse` 事件验证状态上报。

示例（PowerShell）：

```powershell
$env:STACKCHAN_WORKSPACE = 'D:/StackChan-AI-Companion'
```

如果插件直接从本仓库运行，也可以不设置环境变量；脚本会自动寻找仓库根目录下的 `bridge/bridge.py`。

## 生命周期映射

| Antigravity 事件 | StackChan 状态 (`state`) | 细分标签 (`label`) |
|---|---|---|
| `SessionStart` / `PreInvocation` / `PostInvocation` / `PostToolUse` | `thinking` | — |
| `PreToolUse` (`read_file` 等) | `reading` | 工具名 |
| `PreToolUse` (`edit_file` / `write_file`) | `coding` | 工具名 |
| `PreToolUse` (`search_web` / `search_marketplace`) | `searching` | `WEBSEARCHING` |
| `PreToolUse` (`update_steps` / `update_focus`) | `thinking` | `PLANNING` |
| `PreToolUse` (`ask_question`) | `waiting` | — |
| `PreToolUse` (`run_command`) | 按命令启发式分类（`coding`/`running`/`searching`/`reading`） | `TESTING` / `BUILDING` |
| `Stop` (`NO_TOOL_CALL` 等正常结束) | `done` | — |
| `Stop` (`ERROR` / 超限等) | `error` | — |
| `Stop` (`USER_CANCELED`) | `idle` | — |

## 三端按需启停

- 桥接已扩展支持 **DSH、Codex、Antigravity** 三端共同保活：只要任意一个桌面程序在运行，共享桥接（`--desktop`）就会保持运行；三个程序全部退出约 3 秒后自动释放串口/BLE 并退出。
- 当桥接尚未启动时，Antigravity 首次触发非 `idle` 生命周期 Hook 会自动以无窗口后台进程按需拉起共享桥接的 `bridge.py --desktop`（带 3 秒防抖与端口互斥保护，不会重复启动多份桥接）。

## 环境变量（可选）

- `STACKCHAN_BRIDGE_PORT`：默认 `47653`。
- `STACKCHAN_SOURCE`：默认 `antigravity`（可选 `dsh` / `codex`）。
- `STACKCHAN_AUTO_START`：默认 `1`（设为 `0` 可关闭自动拉起桥接）。
- `STACKCHAN_WORKSPACE`：仓库根目录；用于定位 `bridge/bridge.py`。
- `STACKCHAN_BRIDGE_SCRIPT`：共享桥接脚本的完整路径；优先级高于 `STACKCHAN_WORKSPACE`。

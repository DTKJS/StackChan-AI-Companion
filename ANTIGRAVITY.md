# Antigravity 插件

`stackchan-antigravity` 将 Antigravity 的生命周期事件同步到 M5Stack StackChan。它与 DSH、Codex 共用同一个本地桥接程序，并且只发送来源、哈希后的会话 ID、固定状态和短标签，不发送提示词、文件内容或原始工具参数。

## 安装

1. 请核对硬件。机器人应运行本项目的 Neon BLE + HUD 固件；仅安装插件不需要刷写固件。
2. 将 `plugins/stackchan-antigravity/` 复制或链接到 Antigravity 的插件目录。
3. 在 Windows 用户环境变量中设置仓库根目录：

```powershell
[Environment]::SetEnvironmentVariable('STACKCHAN_WORKSPACE', 'D:\StackChan-AI-Companion', 'User')
```

也可以直接设置 `STACKCHAN_BRIDGE_SCRIPT`，指向 `bridge/bridge.py`。这两个变量都不应写入公开仓库；示例中的路径请替换成你自己的路径。

4. 在仓库根目录安装桥接依赖：

```powershell
python -m pip install -r bridge/requirements.txt
```

使用 BLE 时，再安装 `bridge/requirements-ble.txt`。重启 Antigravity 后，插件会在首次生命周期事件到达时按需拉起桥接；若启用了零工具启动触发器，打开 Antigravity 时也会尝试拉起桥接。

## 状态映射

| Antigravity 活动 | StackChan 状态 |
|---|---|
| 计划、更新步骤 | `THINKING / PLANNING` |
| 读取文件、目录或终端 | `READING` |
| 分析文件或页面 | `READING / ANALYZING` |
| 网页或市场搜索 | `SEARCHING / WEBSEARCHING` |
| 编辑或写入文件 | `CODING` |
| 测试、构建、调试命令 | `RUNNING / TESTING`、`BUILDING`、`DEBUGGING` |
| 用户问题或需要输入 | `WAITING` |
| 正常结束、错误、中止 | `DONE`、`ERROR`、`IDLE` |

主屏气泡使用 `AGY` 前缀，详情页显示 `ANTIGRAVITY`。三端任一应用运行时桥接保持运行，三端全部退出约 3 秒后释放串口或 BLE 并退出。

## 配置变量

- `STACKCHAN_WORKSPACE`：仓库根目录，用于寻找 `bridge/bridge.py`。
- `STACKCHAN_BRIDGE_SCRIPT`：桥接脚本完整路径，优先级高于 `STACKCHAN_WORKSPACE`。
- `STACKCHAN_BRIDGE_PORT`：默认 `47653`。
- `STACKCHAN_AUTO_START`：默认 `1`；设为 `0` 可关闭按需启动。
- `STACKCHAN_SOURCE`：默认 `antigravity`，通常不需要修改。

历史 `v2026.12.15` Release 不包含本插件；请从当前 GitHub 仓库取得 `plugins/stackchan-antigravity/`。

# 连接 StackChan：USB 与蓝牙（BLE）

**简体中文** · [English](CONNECTION.en.md)

DSH 和 Codex 使用相同的桥接配置；Antigravity 使用插件环境变量指向同一个仓库。只安装 Codex 时，配置文件也位于 `%USERPROFILE%\.dsh\stackchan-status.json`，不需要另装 DSH。Windows 文件资源管理器可以直接打开 `%USERPROFILE%`。

## 1. 选择连接模式

| `transport` | 模式 | 需要填写 |
|---|---|---|
| `serial` | 仅 USB，默认模式 | `comPort`：设备管理器中的实际串口号 |
| `ble` | 仅蓝牙 | `bleAddress`：机器人状态页的蓝牙地址 |
| `auto` | 自动切换，USB 优先 | `comPort` 和 `bleAddress` |

**USB 连接**：请使用支持数据传输的 USB 线，在 Windows 设备管理器的“端口（COM 和 LPT）”中确认机器人对应的端口。仅充电的线缆无法传输状态。

**蓝牙连接**：`ble` 和 `auto` 都需要安装蓝牙依赖并完成配对。该固件使用低功耗蓝牙，不通过 Wi-Fi 传输状态。

1. 轻触机器人屏幕打开状态页，记下 `BT:` 后的地址。请勿使用 USB 芯片地址。若显示 `BLE NOT READY`，请先检查固件和蓝牙初始化状态。
2. 在 Windows 的蓝牙设置中添加设备，选择 `StackChan Status`。配对时，状态页会将地址临时替换为 `PAIR PIN`。请在电脑上输入该配对码；如果已超时，请重新发起配对。
3. 配对完成后，将 `BT:` 地址填入 `bleAddress`。**请勿在配置中保存配对码。**

## 2. 保存配置

若 `.dsh` 目录或文件不存在，请创建。使用 **UTF-8 无 BOM** 保存，确保文件名不带 `.txt` 后缀。已有配置请先备份，仅修改所需字段，不要粘贴第二个 JSON 对象。以下均为示例值。

**仅 USB：**

```json
{
  "transport": "serial",
  "comPort": "COM7",
  "bridgePort": 47653,
  "autoStartBridge": true
}
```

**自动切换：** 请替换串口号和蓝牙地址。若要使用**仅蓝牙模式**，将下面的 `"transport": "auto"` 改为 `"transport": "ble"`，保留有效的 `bleAddress`。

```json
{
  "transport": "auto",
  "comPort": "COM7",
  "bleAddress": "AA:BB:CC:DD:EE:FF",
  "bridgePort": 47653,
  "autoStartBridge": true
}
```

## 3. 共用一个桥接程序

- **仅使用 DSH**：建议将 `pythonPath` 设为已安装依赖的 `python.exe` 的完整路径。通常无需设置 `workspacePath`。
- **仅使用 Codex**：按需启动任务使用 Codex 自带的 Python。`pythonPath` 和 `autoStartBridge` 不能更改该任务的解释器或开关。
- **同时使用 DSH 和 Codex**：按 Codex 安装指南准备依赖。将 `workspacePath` 设为包含 `bridge/bridge.py` 和 `.build/` 的仓库根目录或 Codex 独立包根目录，例如 `D:/StackChan`。将 `pythonPath` 设为同一套 Python 的 `python.exe` 完整路径。这样即使先启动 DSH，也能使用相同的桥接程序、蓝牙依赖和审批识别组件。
- **加入 Antigravity**：安装 `plugins/stackchan-antigravity/`，并设置 `STACKCHAN_WORKSPACE` 为同一个仓库根目录，或设置 `STACKCHAN_BRIDGE_SCRIPT` 为同一个 `bridge/bridge.py`。三款应用会共同保活这一份桥接。

JSON 路径建议使用 `/`。请填写实际路径，不要写入 `$py`、`$HOME` 或 `%USERPROFILE%`。建议保留端口 `47653`。如需更改，请同时修改 `bridgePort`，并在打开两款应用前将环境变量 `STACKCHAN_BRIDGE_PORT` 设为相同值。环境变量可能覆盖文件配置。

## 4. 验证连接

完全退出正在运行的桌面应用，等待约 3 秒后重新打开。若手动启动了桥接，请在其终端按 Ctrl+C 停止后再启动。请勿重复运行多个桥接程序。

| 检查项目 | 预期结果 |
|---|---|
| 使用 USB 连接后读取文件 | 机器人状态页显示 `USB LIVE`，主屏显示读取表情。 |
| 使用仅蓝牙模式 | 配对连接成功后显示 `BLE LIVE`。 |
| 使用自动切换模式 | 在机器人仍有电的情况下拔下 USB 线，蓝牙连接建立后显示 `BLE LIVE`；重新插入数据线后恢复 `USB LIVE`。切换不会瞬间完成。 |
| 持续显示 `OFFLINE` | 检查桥接进程、串口占用、蓝牙配对和地址。电脑端能访问桥接端口，不代表机器人已经收到状态。 |

重新刷写整片镜像后，若 Windows 保留了旧的配对记录，请移除旧设备并重新配对。请勿公开个人配置、蓝牙地址、配对码、日志或设备备份。

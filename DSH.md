# StackChan Status · DeepSeek Harness 插件

版本 0.5.0（2026-12-15）

把 DeepSeek Harness（DSH）的会话状态实时显示在 M5Stack StackChan（K151 / CoreS3）上：屏幕表情、底座灯、舵机动作跟随当前工作状态。只走本机回环和 USB/蓝牙，不发送对话正文、提示词或工具参数。

## 包内文件

- `stackchan-status/` —— 要安装的插件目录，含 `package.json`、`index.mjs`（主程序）、`client.js`（设置页）、`bridge/`（Python 桥接）
- `README.md` —— 本说明

## 环境要求

- Windows 10/11；DSH Desktop（本插件在 DSH 0.2.2-rc.1 上验证过）
- StackChan K151 机器人，已刷好配套状态固件（Neon 30 FPS 版本；固件不在本包内）
- 机器人通过 USB 连电脑（会枚举出一个 COM 口；USB 数据线直连，别用只充电的线）
- Python 3.9+（开发环境 3.12）：
  - 必需：`pyserial`，见 `stackchan-status/bridge/requirements.txt`
  - 可选（蓝牙回退）：`bleak`，见 `requirements-ble.txt`；需要 Python 3.11+

## 安装

1. 把 `stackchan-status` 整个文件夹放到一个固定位置，之后不要删。例如 `D:\stackchan\stackchan-status`。
2. 用 DSH 的「插件管理」安装这个本地插件目录：在「包名或地址」中填 `stackchan-status` 文件夹的绝对路径（含 `package.json` 的那一层），例如 `D:/stackchan/stackchan-status`；装好后启用 `stackchan-status`。
   命令行方式（Web profile）：

   ```powershell
   dsh plugin --profile web add "file:D:/stackchan/stackchan-status" --offline --ignore-scripts
   ```

3. 给插件会用的 Python 安装依赖：

   ```powershell
   C:\Python312\python.exe -m pip install -r D:\stackchan\stackchan-status\bridge\requirements.txt
   ```

   要用蓝牙再加 `-r D:\stackchan\stackchan-status\bridge\requirements-ble.txt`。
4. 完全退出并重新打开 DSH。插件会自动拉起桥接（默认端口 47653），并在本机生成日志 `%USERPROFILE%\.dsh\stackchan-plugin.log`。

## 配置

DSH 设置里打开 **StackChan Status** 页面：串口（自动检测或手填）、桥接端口（默认 47653）、Python 路径、随 DSH 启动、保存并重启桥接 / 重启桥接 / 跑一遍自检。

更完整的选项在 `%USERPROFILE%\.dsh\stackchan-status.json`（UTF-8，**不要带 BOM**；写 BOM 会让插件读配置失败）：

```json
{
  "comPort": "COM3",
  "transport": "serial",
  "bridgePort": 47653,
  "autoStartBridge": true,
  "pythonPath": "C:/Python312/python.exe",
  "bleAddress": ""
}
```

| 键 | 说明 |
|---|---|
| `comPort` | 机器人的 COM 口 |
| `transport` | `serial`（USB 串口，默认）、`auto`（优先 USB，掉线走已配对蓝牙）、`ble`（仅蓝牙）、`midi`（合并 USB-MIDI 固件） |
| `bridgePort` | 本机回环端口，默认 47653 |
| `autoStartBridge` | DSH 启动时自动拉起桥接 |
| `pythonPath` | **建议填** `python.exe` 的实际路径；不填时插件会找本机 Codex 运行时、PATH 上的 python，或退回 PowerShell 启动脚本 |
| `bleAddress` | 蓝牙地址（机器人状态页 `BT:` 后那串），`transport` 为 `auto` 或 `ble` 时使用 |
| `workspacePath` | 可选；一般不用填 |

> 注意：DSH 设置页目前**不会写回 `transport` 和 `bleAddress`**。这两项请直接改上面的 JSON，然后重启桥接或重开 DSH。设置页保存的其他字段会覆盖 JSON 里的对应值。
> 也可以用环境变量覆盖同名项：`STACKCHAN_COM_PORT`、`STACKCHAN_TRANSPORT`、`STACKCHAN_BRIDGE_PORT`、`STACKCHAN_AUTOSTART`、`STACKCHAN_PYTHON`、`STACKCHAN_WORKSPACE`、`STACKCHAN_BLE_ADDRESS`。

首次使用建议先确认 `pythonPath` 指向的 Python 已执行第 3 步的 `pip install`，否则桥接会因为缺少 `pyserial` 启动失败。

## 状态对应（0.5.0）

- 基础状态（不带标签）：IDLE / THINKING / READING / SEARCHING / CODING / RUNNING / WAITING / DONE / ERROR / OTHER
- 细分标签（仅在宿主给出真实信号时发送）：WEBSEARCHING、TESTING、BUILDING、DEBUGGING、PLANNING、RESPONDING、COMPACTING
- `ANALYZING` / `REVIEWING` / `CHECKING` 当前 DSH 没有对应信号，暂时不会出现。

细分标签是固件里的固定名称，不是工具名；基础状态也不再带工具名。基础 10 状态兼容旧固件；10 个细分标签需要 Neon 30 FPS 固件。

## 排查

- 日志：`%USERPROFILE%\.dsh\stackchan-plugin.log`
- 设置页点「跑一遍自检」验证显示链路；点「重启桥接」
- 机器人没反应：确认选对 COM 口、该端口没被串口监视器或 M5Burner 占用、`pyserial` 已安装
- 蓝牙：固件必须是带蓝牙的版本；Windows 里先手动配对机器人；`transport` 设 `auto` 或 `ble`，`bleAddress` 填机器人状态页的 `BT:` 地址
- 卸载：在 DSH 插件管理里移除 `stackchan-status` 即可；磁盘上的文件可自行保留或删除

## 版本

0.5.0。更新内容：按真实工具/命令/宿主事件识别细分动作（不再用工具名当标签，不再无条件把 `blocked` 当等待），并发调用各自保留标签并在结束时恢复；使用固定大写标签。协议与固件的其余部分不变。

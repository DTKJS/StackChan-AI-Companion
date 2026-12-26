# DeepSeek Harness 插件安装指南

**简体中文** · [English](DSH.en.md)　|　[USB 与蓝牙配置](CONNECTION.md)

`stackchan-status` 0.5.0 将 DeepSeek Harness（DSH）的会话状态显示在 StackChan K151 上。可独立使用，无需安装 Codex。以下步骤适用于 Windows x64 的 DSH Desktop，原插件的验证环境为 DSH 0.2.2-rc.1。

## 1. 选择插件目录

| 安装来源 | 在 DSH Desktop 中选择的目录 |
|---|---|
| 仓库源码 | `dsh-plugin/` |
| 独立包或完整套件中的 DSH 压缩包 | 解压后的 `stackchan-status/` |

请选择直接包含 `package.json`、`index.mjs`、`client.js` 和 `bridge/` 的目录，不要选择 ZIP 文件或上一级目录。请将插件放在固定位置。

## 2. 准备 Python 和配置文件

**仅使用 DSH：** 推荐 Python 3.12 x64。在上一步选定的插件目录中打开 PowerShell。请将示例路径替换为本机 `python.exe` 的完整路径。

```powershell
$py = 'C:/Python312/python.exe'
& $py -V
& $py -m pip install -r bridge/requirements.txt
```

使用仅蓝牙模式或自动切换模式时，还需安装以下依赖（Python 3.11 或更高版本）：

```powershell
& $py -m pip install -r bridge/requirements-ble.txt
```

请按[连接指南](CONNECTION.md)创建或更新 `%USERPROFILE%\.dsh\stackchan-status.json`。建议明确填写 `pythonPath`，以便插件通过 `--desktop` 启动桥接。仅使用 USB 的配置示例：

```json
{
  "pythonPath": "C:/Python312/python.exe",
  "comPort": "COM7",
  "transport": "serial",
  "bridgePort": 47653,
  "autoStartBridge": true
}
```

**同时使用 Codex：** 如果已按 Codex 指南安装依赖，不必重复安装。请将 `pythonPath` 指向同一解释器，将 `workspacePath` 指向包含 `bridge/` 和 `.build/` 的仓库根目录或 Codex 独立包根目录。不要将其指向 `plugins/stackchan-codex/`。

## 3. 在 DSH Desktop 中启用

1. 打开“插件管理”，在“包名或地址”中填写第 1 步所选目录的绝对路径，安装并启用 `stackchan-status`。仅在 Web 版中安装插件不会在桌面版中启用它。
2. 完全退出并重新打开 DSH。启用 `autoStartBridge` 后，插件会在 DSH 启动时检查本机端口，必要时启动桥接。它不会在 Windows 开机时独立运行。
3. 在设置中打开 **StackChan Status**。可以检测并选择 USB 串口、设置桥接端口和 Python 路径，以及启用或关闭随 DSH 启动桥接的选项。
4. `transport`、`bleAddress` 和 `workspacePath` 请在 JSON 文件中修改。设置页没有这些输入框。修改后请完全退出相关桌面应用，再重新打开所需应用。若桥接由 Codex 或 Antigravity 启动，DSH 的重启按钮不会终止该进程。

## 4. 验证状态显示

在设置页运行自检可以验证显示链路。自检会暂时显示一组样例状态，不能验证真实任务的分类。请再让 DSH 读取文件、检索代码、编辑文件或运行测试。

| DSH 活动 | 预期状态 |
|---|---|
| 读取文件、获取网页内容 | `READING` |
| 搜索本地代码、搜索网页 | `SEARCHING`、`WEBSEARCHING` |
| 修改文件、执行一般命令 | `CODING`、`RUNNING` |
| 运行测试、构建、调试 | `TESTING`、`BUILDING`、`DEBUGGING` |
| 制订计划、输出回答、压缩上下文 | `PLANNING`、`RESPONDING`、`COMPACTING` |
| 等待审批或回答交互式问题 | `WAITING` |

插件按 DSH 事件和命令特征分类。`never` 审批策略下的审批记录、单独的 `blocked` 结束原因及耗时操作不会直接触发等待表情。DSH 0.5.0 暂不单独报告 `ANALYZING`、`REVIEWING` 或 `CHECKING`。

## 排查与卸载

- **桥接未运行**：检查 `pythonPath`、已安装的依赖和 `autoStartBridge`。如未显式指定可用解释器，备用 PowerShell 启动脚本可能只使用 USB 串口，且不随桌面应用退出。
- **桥接可访问但机器人无响应**：核对 `USB LIVE` 或 `BLE LIVE`、串口占用、蓝牙配对及地址。诊断日志位于 `%USERPROFILE%\.dsh\stackchan-plugin.log`，分享前请移除本机路径和设备信息。
- **设置与预期不符**：检查 `STACKCHAN_COM_PORT`、`STACKCHAN_BRIDGE_PORT`、`STACKCHAN_TRANSPORT`、`STACKCHAN_BLE_ADDRESS`、`STACKCHAN_AUTOSTART`、`STACKCHAN_PYTHON` 和 `STACKCHAN_WORKSPACE` 环境变量。
- **卸载**：在 DSH Desktop 插件管理中移除 `stackchan-status`。若 Codex 仍使用桥接，请保留共享配置和依赖。

# StackChan Codex Status · 0.3.0

适用：Windows x64、支持本地插件和 Hooks 的 Codex 桌面应用、已安装配套固件的 StackChan K151。插件按真实活动更新屏幕，不轮播。**只安装插件不等于启动桥接**：插件产生事件，Python 桥接负责连接设备，Windows 启动事件负责按需拉起桥接。无需安装 DSH。

## 1 · 准备目录和 Python

完整解压，放到固定、仅由本用户管理的本地目录。本文命令都从含 `.agents/`、`plugins/`、`bridge/`、`tools/` 的根目录执行。请保留点号目录，包括 `.build/codex_approval.dll`。先核对哈希并审阅 Hooks、启动脚本和原生组件的源码。使用 PowerShell，不需管理员权限。

```powershell
$py = Join-Path $HOME '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
if (!(Test-Path $py)) { throw 'Codex Python runtime not found; see manual mode' }
& $py -V
& $py -m pip install --target .build/python -r bridge/requirements.txt
# 仅使用 USB 时可跳过下一行。蓝牙需要 Python 3.11+、Windows BLE/WinRT
& $py -m pip install --target .build/ble-python -r bridge/requirements-ble.txt
```

本机参考环境为 Python 3.12 x64、pyserial 3.5、bleak 3.1.0。依赖不随 ZIP 分发，首次安装通常需要网络。若命令失败，先解决依赖，不要继续注册任务。不要把个人配置、缓存和日志提交到仓库。

## 2 · 连接机器人

先用支持数据的 USB 线，查看 Windows 设备管理器中的端口号。配置文件固定为 `%USERPROFILE%\.dsh\stackchan-status.json`，即使只使用 Codex 也相同。没有就创建目录和 UTF-8 无 BOM 文件；已有文件请备份后合并字段，勿覆盖其他配置。示例：

```json
{
  "comPort": "COM7",
  "bridgePort": 47653,
  "transport": "serial",
  "autoStartBridge": true
}
```

- `COM7` 换成本机端口。推荐使用默认 `47653`；自定义端口时，两个应用启动前还要设置相同的 `STACKCHAN_BRIDGE_PORT`。
- **启用无线**：点机器人屏幕看状态页 `BT:`，Windows 蓝牙设置里添加 `StackChan Status`，按状态页 `PAIR PIN` 完成配对。配置中把 `transport` 改为 `auto` 并加 `"bleAddress": "AA:BB:CC:DD:EE:FF"`，换成实际 `BT:` 地址，而不是 USB 芯片地址。不要保存 PIN。`auto` 优先 USB，失去 USB 后尝试已配对的 BLE；`ble` 仅蓝牙。修改后需重启桥接。
- **同时安装 DSH**：建议再把 `workspacePath` 填成这个根目录（如 `D:/StackChan`，里面应有 `bridge/bridge.py` 与 `.build/`），`pythonPath` 填成 `$py` 显示的完整路径，使用正斜杠。这样 DSH 先开也会用同一套依赖和审批识别 DLL。不要把 `$py` 或 `%USERPROFILE%` 当字面值写入 JSON。若 DSH 另有插件目录，`workspacePath` 仍指向 Codex 桥接根目录。

## 3 · 安装并启用

在含 `.agents/plugins/marketplace.json` 的目录运行。若同名市场或启动任务已存在，先查是否属于别的安装，勿覆盖。CLI 需支持下列子命令，可先运行 `codex plugin --help`。

```powershell
codex plugin marketplace add .
codex plugin add stackchan-codex@stackchan-local
codex plugin list --marketplace stackchan-local --json
# 可选但推荐：注册当前用户的按需启动任务
.\tools\install-codex-launch.ps1
```

检查 Codex 的 Hooks 设置或 `/hooks`，仅信任自己核对过的 `stackchan-codex@stackchan-local` 命令。**完全退出并重开桌面应用，开启一个新会话**。`StackChan-Codex-OnDemand` 监听 Windows AppModel 事件 201，仅适配脚本中的 `OpenAI.Codex_2p2nqsd0c76g0!App` 与 Python 运行时路径。不是开机常驻；单独运行 CLI 不会触发。两端都退出约 3 秒后桌面桥接自动退出，缩到托盘不等于退出。

### 不用计划任务或没有配套运行时

使用自己的 Python 3.12 x64，Windows 钩子在缺少内置 Python 时还需要 `py.exe -3` 可用。用同一个解释器安装依赖并手动运行；先确认端口空闲。若 DSH 已拉起桥接，不必再运行。

```powershell
py -3.12 -m pip install -r bridge/requirements.txt -r bridge/requirements-ble.txt
# 先打开桌面应用，再运行。自动读取第 2 节配置
py -3.12 -B bridge/bridge.py --desktop
```

仅 CLI 或非标准安装路径可在单独终端改用 `py -3.12 -B bridge/bridge.py --port COM7`；此模式不自动退出，结束后按 Ctrl+C。不要同时开启两个桥接。手动运行不带 `--desktop` 时无桌面标题增强。

## 4 · 验收与隐私

让 Codex 读取文件、修改一个测试文件、运行 `node --test`，屏幕应随实际活动切换为 `READING`、`CODING`、`TESTING`，完成后回到待机。插件故障不会替用户批准操作。桌面应用版本、事件可见性与任务时长都会影响显示；很短的活动可能不单独显示。

| 数据来源 | 功能和限制 |
|---|---|
| 11 个本地 Hooks | 按事件、工具和命令位置分类。只向 `127.0.0.1:47653/event` 发来源、会话 ID 的 SHA-256、状态与固定标签，不发原始命令、文件路径或聊天正文。离线不补发 |
| 桌面活动标题 | `bridge/display.py` 只读本机 `state_5.sqlite` 定位匹配的活动会话，按新追加的活动摘要标题判断检查、分析等阶段。格式变化可能退回基础状态 |
| Windows 人工审批 | `PermissionRequest` 触发核实；`.build/codex_approval.dll` 通过 Windows 辅助功能接口检查可见批准/拒绝选项，不点击、不代批。窗口不可见、系统语言不匹配或缺 DLL 时可能不显示 `WAITING` |
| 扩展事件 | 普通网页搜索工具可触发 `WEBSEARCHING`。桌面原生搜索可能需额外本地事件，`RESPONDING` 等可能需实时流。常规安装不会改写 Codex 配置或开启遥测 |

高级接入：`hooks/stream.py` 位于 `plugins/stackchan-codex/` 内，可读取实时 JSONL；桥接另支持可选的本地 `/v1/logs`。详见 [可选事件与隐私说明](OPTIONAL-EVENTS.md)。不需要就不启用。桥接仅监听回环地址，**不是认证边界**；不要暴露端口或在不可信的多用户环境启用事件导出。

## 5 · 排查、迁移和卸载

- 没有反应：检查插件与钩子信任、USB 数据线、COM 口、串口是否被占用、解释器和依赖目录。`Get-NetTCPConnection -LocalPort 47653 -State Listen` 可查看本机监听。不要为了测试让两个桥接抢同一设备。
- 不接硬件：没有其他桥接时，先执行 `& $py -B bridge/bridge.py --preview`，再从另一终端发起真实工具调用，观察状态。Ctrl+C 退出。
- 蓝牙不通：确认 Windows 已配对、`BT:` 地址正确、BLE 依赖安装到了实际启动的解释器或对应目录。需重启时先退出两端再打开。整片刷机后可能需要删除电脑端旧配对再重新添加。
- 原生组件可审阅 `tools/codex_approval.cpp`；有 MinGW-w64 x64 `g++` 时可在退出桥接后执行 `.\tools\build-approval.ps1` 自行编译。请勿使用不明 DLL。
- 迁移前在旧目录执行 `.\tools\install-codex-launch.ps1 -Remove`，确认 DSH 没有引用旧目录，再重新配置。卸载插件用 `codex plugin remove stackchan-codex@stackchan-local`。共享配置和 DSH 插件按需保留。

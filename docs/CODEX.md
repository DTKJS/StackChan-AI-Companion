# Codex 插件安装指南

**简体中文** · [English](CODEX.en.md)　|　[USB 与蓝牙配置](CONNECTION.md) · [可选事件与隐私](OPTIONAL-EVENTS.md)

`stackchan-codex` 0.3.0 · Windows x64 · 支持本地插件和 Hooks 的 Codex 桌面应用及 CLI。无需安装 DSH。插件负责报告工作状态，桥接程序负责连接机器人，Windows 计划任务用于按需启动桥接。

## 1. 准备安装目录

请将仓库或独立包完整解压到固定目录。下列命令均在包含 `.agents/`、`plugins/`、`bridge/` 和 `tools/` 的根目录中用 PowerShell 执行。请保留 `.build/codex_approval.dll` 和插件下的 `.codex-plugin/`。安装前请核对文件校验值，并审阅插件钩子和启动脚本。

## 2. 安装桥接依赖

以下命令使用 Codex 自带的 Python。参考环境为 Python 3.12 x64、pyserial 3.5、bleak 3.1.0。首次安装需要下载依赖。找不到内置解释器时，请改用下方的“手动启动”方式。

```powershell
$py = Join-Path $HOME '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
if (!(Test-Path -LiteralPath $py)) { throw 'Codex Python runtime not found' }
& $py -V
& $py -m pip install --target .build/python -r bridge/requirements.txt
```

仅蓝牙模式和自动切换模式还需安装蓝牙依赖（Python 3.11 或更高版本）：

```powershell
& $py -m pip install --target .build/ble-python -r bridge/requirements-ble.txt
```

如安装失败，请排查后再继续。请按照[连接指南](CONNECTION.md)设置串口或蓝牙地址。与 DSH 共用桥接程序时，可运行 `$py` 和 `(Get-Location).Path`，将输出分别填入 `pythonPath` 和 `workspacePath`。

## 3. 安装插件

若 CLI 不识别以下命令，请先运行 `codex plugin --help` 核对版本和可用子命令。若已添加同名市场，请确认它指向当前目录，再跳过第一条命令。

```powershell
codex plugin marketplace add .
codex plugin add stackchan-codex@stackchan-local
codex plugin list --marketplace stackchan-local --json
```

在 Codex 的 Hooks 设置或 CLI 的 `/hooks` 中核对并信任来自 `stackchan-codex@stackchan-local` 的命令。安装插件并不等于已授权执行钩子。请勿批准来源不明的命令。

## 4. 选择一种启动方式

### 随桌面应用启动

```powershell
.\tools\install-codex-launch.ps1
```

脚本为当前用户注册 `StackChan-Codex-OnDemand`。它监听 Windows AppModel 事件 201，匹配 `OpenAI.Codex_2p2nqsd0c76g0!App`，并使用内置的 `pythonw.exe`。这不是开机启动项，也不会因单独运行 CLI 而触发。若安装路径或应用标识不匹配，请使用手动方式。

完全退出并重新打开 Codex，再创建本地会话。若 DSH 或 Antigravity 已启动桥接，请勿手动启动第二个实例。三款桌面应用都退出后，桥接通常会在约 3 秒后关闭。

### 手动启动

没有内置 Python 或不使用计划任务时，请安装 Python 3.12 x64。Windows 钩子在找不到内置 Python 时会调用 `py.exe -3`，请确认该命令可用。先打开受支持的桌面应用，再在独立终端运行：

```powershell
py -3.12 -m pip install -r bridge/requirements.txt -r bridge/requirements-ble.txt
py -3.12 -B bridge/bridge.py --desktop
```

仅使用 CLI 或桌面进程无法识别时，可将第二条命令替换为 `py -3.12 -B bridge/bridge.py --port COM7`，将 `COM7` 改为实际串口号。该命令只启用 USB，不读取桌面连接配置，不检测活动标题或审批窗口，需按 Ctrl+C 退出。

## 5. 验证与排查

请让 Codex 读取一个文件、编辑测试文件，再运行 `node --test`。对应状态通常是 `READING`、`CODING` 和 `TESTING`。短暂活动可能在屏幕刷新前结束。

| 现象 | 检查方法 |
|---|---|
| 屏幕没有变化 | 检查插件是否启用、Hooks 是否已获信任。运行 `Get-NetTCPConnection -LocalPort 47653 -State Listen` 查看本机监听情况，然后检查[设备连接](CONNECTION.md)。 |
| 只想确认插件是否产生事件 | 在没有其他桥接运行时执行 `& $py -B bridge/bridge.py --preview`（手动安装时将 `& $py` 替换为 `py -3.12`），从另一终端发起任务。预览模式不访问机器人；按 Ctrl+C 退出。 |
| 没有出现 `WAITING` | 权限请求只会触发检查。桌面桥接还须识别可见的审批选项。窗口最小化、界面语言不匹配或缺少 DLL 都可能导致不显示。组件不点击按钮、不改变权限。 |
| 看不到部分细分状态 | 基础安装使用 11 个 Hooks。内置网页搜索、回复流等可能需要[可选事件源](OPTIONAL-EVENTS.md)。普通安装不会修改 `config.toml` 或启用遥测。 |

审批识别组件的源码位于 `tools/codex_approval.cpp`。如需自行编译，请退出桥接，使用 MinGW-w64 x64 的 `g++` 运行 `.\tools\build-approval.ps1`。

## 6. 迁移或卸载

若已注册按需启动任务，请先在原目录运行 `.\tools\install-codex-launch.ps1 -Remove`。卸载插件请执行 `codex plugin remove stackchan-codex@stackchan-local`。移动目录前请检查 DSH 的 `workspacePath` 和本地插件市场路径。仍在使用 DSH 时请保留共享配置及其依赖。

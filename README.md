# StackChan Neon · Codex + DeepSeek Harness

**Windows x64　·　M5Stack StackChan K151　·　USB / Bluetooth LE　·　2026.12.15**

把一台桌面机器人变成两个编程助手共用的工作状态指示器。读取代码时戴上眼镜，搜索时举起放大镜，运行测试时显示试管。两端可以单独使用，也能同时工作。屏幕显示的是实际收到的任务事件，不是当前前台窗口，也不是定时轮播。

![Neon 眨眼过渡预览](firmware/preview/blink-30fps.gif)

## 从哪里开始

| 组件 | 版本 | 说明 |
|---|---|---|
| 机器人 | Neon BLE + HUD · 2026.12.15 | [固件安装、局部升级与编译](firmware/README.md) |
| Codex | `stackchan-codex` 0.3.0 | [本地市场、Hooks、按需启动与蓝牙](CODEX.md) |
| DeepSeek Harness | `stackchan-status` 0.5.0 | [DSH Desktop 插件说明](DSH.md)；在此仓库中选择 `dsh-plugin/` 作为安装目录，替代独立包里的 `stackchan-status/` |

1. **先看硬件。** 只支持本文指定的 K151（ESP32-S3，16 MiB）。机器人已有同款 BLE + HUD 固件就跳过刷机。首次刷整片前务必备份，整片写入会覆盖旧固件、设置与蓝牙绑定。固件组件通过离线校验，新组装的整片文件尚未单独刷机验收。
2. **选一端或两端。** Codex 从仓库根目录按 [CODEX.md](CODEX.md) 安装；DSH Desktop 选择含 `package.json` 的 `dsh-plugin/`。本仓库已展开两套源码，不需要先下载所有 ZIP。请保留 `.agents/`、`.build/codex_approval.dll` 和插件下的 `.codex-plugin/`。
3. **先 USB，后蓝牙。** 电脑端默认共享 `%USERPROFILE%\.dsh\stackchan-status.json` 和 `127.0.0.1:47653`。填对 COM 口。无线模式在 Windows 配对 `StackChan Status` 后配置 `transport: auto` 和真实 `bleAddress`。双端共用时将 `workspacePath` 指向仓库根目录，`pythonPath` 指向安装了依赖的 Python；两套应用完全退出再重开。
4. **实际试一次。** 先读文件，再测试或构建；双端同时运行时，优先显示需要人工处理的事项，再显示工作，最后显示终态。同级按最近活动切换。桌面版按需启停配置成功后，最后一个应用真正退出约 3 秒，桥接随之退出。

## 机器人会显示什么

![24 种表情一览](firmware/preview/firmware-preview.png)

| 类型 | 动作 |
|---|---|
| 10 个基础状态 | `IDLE` · `THINKING` · `READING` · `SEARCHING` · `CODING` · `RUNNING` · `WAITING` · `DONE` · `ERROR` · `OTHER` |
| 10 个细分表情 | `PLANNING` · `WEBSEARCHING` · `ANALYZING` · `REVIEWING` · `CHECKING` · `TESTING` · `DEBUGGING` · `BUILDING` · `RESPONDING` · `COMPACTING` |
| 4 个设备状态 | `BOOT` · `OFFLINE` · `SLEEP` · `WAKING` |

目标 30 FPS，普通切换约 240 ms，支持状态灯、声音与头部动作。表情数量不代表每个宿主都会产生全部事件。DSH 0.5.0 目前没有独立的分析、审阅、检查信号；Codex 原生搜索和回复阶段可能需要可选事件源。没有可靠信号时保留基础表情。

## 工作原理

```text
Codex Hooks ─┐                               ┌─ USB 串口（优先）
             ├─ 本机 /event → Python 共享桥接 ┤                    → K151
DSH 事件 ────┘                               └─ 已配对的 BLE
```

插件只传来源、会话哈希、状态和固定短标签。桌面桥接可在本机读取匹配的活动标题、核实可见审批控件，绝不代替用户批准。查看 [隐私与可选事件](OPTIONAL-EVENTS.md)。不要把配置、配对码、日志、会话文件或原机 Flash 备份提交到仓库。

开发入口：`bridge/events.py` 定义 `SC 0` 至 `SC 9`，`firmware/StackChanStatus/neon_state.h` 定义细分表情匹配。例：`running + TESTING` 由桥接转成 `SC 5 TESTING`（DSH）或 `SC 5 CODEX TESTING`（Codex），以 LF 结尾。两个插件使用同一份协议，不需要分别刷固件。

## 校验与测试

`SHA256SUMS.txt` 是发布时的文件摘要，不是数字签名。修改前，可在根目录用 PowerShell 核对：

```powershell
Get-Content SHA256SUMS.txt | ForEach-Object {
  $hash, $file = $_ -split '  ', 2
  if (!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file).Hash -ne $hash) { throw $file }
}
```

本机回归测试（Python 3.12、Node.js、MinGW-w64；使用模拟串口与 BLE，不刷机）：

```powershell
python -B -X utf8 -m unittest discover -s tests -p 'test_*.py'
node --test tests/dsh.test.mjs
# C++ 协议、表情、蓝牙帧、电量显示测试
foreach ($t in 'protocol_test','neon_state_test','ble_frame_test','status_hud_test') {
  g++ -std=c++17 "tests/$t.cpp" -o ".build/$t.exe"
  if ($LASTEXITCODE) { throw $t }; & ".build/$t.exe"; if ($LASTEXITCODE) { throw $t }
}
```

这是面向指定硬件和桌面环境的社区项目，不是设备厂商或 AI 平台的官方发布。随包第三方声明见 `firmware/licenses/`；项目本身未指定开源许可证。

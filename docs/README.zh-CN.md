<div align="center">

# StackChan AI Companion

**AI 还在忙，还是在等我批准？不用切换窗口，抬头看看桌上的 StackChan。**

[English](../README.md) · **简体中文** · [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/DTKJS/StackChan-AI-Companion?style=flat-square&color=38d9ff)](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25)
[![Hardware](https://img.shields.io/badge/Hardware-M5Stack%20StackChan%20K151-1e293b?style=flat-square&logo=espressif&logoColor=white)](../firmware/README.md)
[![Agents](https://img.shields.io/badge/Agents-Codex%20%7C%20DSH%20%7C%20Antigravity-7c3aed?style=flat-square)](#手动安装)
[![Transport](https://img.shields.io/badge/Transport-USB%20%26%20BLE%20自动切换-10b981?style=flat-square)](CONNECTION.md)
[![License](https://img.shields.io/badge/License-非商业使用许可%201.0-f59e0b?style=flat-square)](LICENSE.zh-CN.md)

[下载完整双语套件 (v2026.12.25)](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip) · [版本说明](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25) · [连接指南](CONNECTION.md) · [AI 助手自动配置手册 (`AGENTS.md`)](../AGENTS.md)

<br>

![StackChan AI Companion 桌面三端联动动态演示](../firmware/preview/hero-demo.gif)

</div>

让桌面的 **M5Stack StackChan K151** 实时显示 **DeepSeek Harness（DSH）**、**OpenAI Codex** 和 **Google Antigravity** 的工作状态。读文件时，机器人戴上眼镜；搜索时，举起放大镜；跑测试时，眼睛变成两支冒泡的绿试管；需要你批准时，它会歪头亮起暖黄光和问号并轻声提醒。

---

## 核心特性

- **三助手共用一台机器人**：同时支持 **Codex**、**DSH** 与 **Antigravity**（也可只装一款）。等待确认优先于正在进行的工作，共享桥接按需自动启动，三端全部退出约 3 秒后自动释放连接。
- **24 种 30 FPS Neon 动态表情**：常规状态之间通过约 240 毫秒的眨眼平滑衔接，配套 RGB 氛围灯、舵机微动与提示音。
- **USB 与低功耗蓝牙（BLE）自动切换**：默认 USB 串口，支持仅蓝牙模式或自动模式（优先 USB，拔线切蓝牙，插回自动切回）。
- **长期插电防过充保护**：检测到 AXP2101 电源管理芯片时自动将充电截止电压限制在 **4.0 V**（维持约 75%–80% 电量），减缓桌面长期供电带来的电池老化与鼓包风险。
- **纯本机隐私设计**：插件仅向 `127.0.0.1:47653/event` 发送来源、会话 ID 的 SHA-256 哈希、固定状态码和可选短标签，绝不传输提示词、代码正文或命令输出。

---

## 让你的 AI 助手一键配置（Agent-Ready）

如果你习惯直接把项目交给 Codex、Antigravity、Claude Code 或 Cursor 来配置，可以直接复制下面这段提示词，你的助手会严格按照仓库内的 [`AGENTS.md`](../AGENTS.md) 完成安装与自检：

```text
请克隆 https://github.com/DTKJS/StackChan-AI-Companion 并严格按照仓库里的 AGENTS.md，在这台 Windows x64 电脑上为我已安装的 AI 助手（Codex / DSH / Antigravity）完成 StackChan AI Companion 的桥接依赖安装与插件配置，使用离线测试和 `--preview` 模式验证链路；在刷写任何固件或修改我已有的个人配置文件之前请先向我确认。
```

> **暂时还没有 StackChan K151 硬件？** 你依然可以在电脑上运行 `python -B bridge/bridge.py --preview` 体验状态联动，或通过简单的本机回环接口（`POST http://127.0.0.1:47653/event`）接入你自己的自定义助手或 ESP32 桌面小屏。

---

## 手动安装

1. **请核对硬件。** 适用于 **M5Stack StackChan K151**（CoreS3、ESP32-S3、16 MiB Flash）和 **Windows x64**。若机器人已运行 `v2026.12.25` 固件，仅更新电脑插件无需重新刷写。
2. **选择组件。** 从 [Release 页面](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25) 下载[完整套件](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip)或独立组件压缩包，也可直接按下方表格从仓库源码安装。
3. **配置连接。** 默认使用 USB 串口。若要使用蓝牙或自动切换，先在 Windows 中配对 `StackChan Status`，再参照[连接指南](CONNECTION.md)配置。
4. **验证状态显示。** 让助手读取文件再运行测试，机器人应自动切换对应助手名称与动态表情。

| 组件 | 版本与说明 | 从仓库安装 | 从 Release 独立包 / M5Burner |
|---|---|---|---|
| **Codex** | [0.3.0 · 安装指南](CODEX.md) | `plugins/stackchan-codex/` | 含 `.agents/` 的解压目录 |
| **DeepSeek Harness** | [0.5.0 · 安装指南](DSH.md) | `dsh-plugin/` | `stackchan-status/` |
| **Antigravity** | [0.1.0 · 安装指南](ANTIGRAVITY.md) | `plugins/stackchan-antigravity/` | 解压目录中的 `plugins/stackchan-antigravity/` |
| **K151 固件** | [Neon BLE + HUD · 2026.12.25](../firmware/README.md) | `firmware/StackChanStatus/`（源码） | 预编译 `.bin` 请从 [Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) 或 **M5Burner** 获取 |

> **从 `v2026.12.15` 升级？** 若计划使用 Antigravity，请将电脑端桥接与机器人固件一并升级至 `v2026.12.25`，以启用三端按需启停、审批弹窗检测以及 `AGY` / `ANTIGRAVITY` 屏幕显示（局部升级可保留蓝牙配对）。
>
> **刷写前请备份。** 整片写入会覆盖原有固件、设置和蓝牙配对信息。请先阅读[固件指南](../firmware/README.md)。

---

## 连接与优先级

| 连接模式 | `transport` | 工作方式 |
|---|---|---|
| **仅 USB**（默认） | `serial` | 通过 USB 数据线连接，不启用蓝牙传输。 |
| **仅蓝牙** | `ble` | 通过已配对的低功耗蓝牙设备传输，需配置 `bleAddress`。 |
| **自动切换** | `auto` | 优先使用 USB，串口不可用时切换至已配对蓝牙，USB 恢复后自动切回，需配置 `bleAddress`。 |

同时使用多个助手时，**等待用户确认（`WAITING`）** 优先于进行中的工作，工作优先于完成或错误提示。机器人仅负责提醒，批准操作始终保留在你的电脑端。

---

## 24 种 Neon 表情

![Neon 系列 24 种表情，按基础状态、细分活动和设备状态排列](../firmware/preview/firmware-preview.png)

| 类型 | 屏幕状态 |
|---|---|
| **10 种基础状态** | `IDLE` · `THINKING` · `READING` · `SEARCHING` · `CODING` · `RUNNING` · `WAITING` · `DONE` · `ERROR` · `OTHER` |
| **10 种细分活动** | `PLANNING` · `WEBSEARCHING` · `ANALYZING` · `REVIEWING` · `CHECKING` · `TESTING` · `DEBUGGING` · `BUILDING` · `RESPONDING` · `COMPACTING` |
| **4 种设备状态** | `BOOT` · `OFFLINE` · `SLEEP` · `WAKING` |

---

## 数据隐私、开发与校验

- **数据与隐私**：插件仅向本机 `127.0.0.1:47653/event` 发送来源、会话 ID 哈希、固定状态和短标签。启用可选遥测前请先阅读[可选事件与隐私](OPTIONAL-EVENTS.md)。
- **开发与校验**：[文件校验与离线测试](DEVELOPMENT.md) · [固件构建](../firmware/README.md) · [状态编码](../bridge/events.py) · [表情映射](../firmware/StackChanStatus/neon_state.h) · [第三方组件声明](../firmware/licenses/README.md)

---

## 非商业使用许可

希望 StackChan 也能来到你的桌面上。你可以直接用这 **24 种 Neon 表情**，也可以改动画、改代码，接入自己喜欢的助手。**非商业使用免费，无需单独申请，也不必公开自用的修改。**

- **免费分享**：分享原版或修改版时，请保留版权声明和 DTKJS 署名，附上项目链接和许可全文，注明改动，并对项目内容及其改编部分沿用同一许可。
- **禁止商用**：不得出售固件、插件或素材，不得收费代刷，也不得将它们预装到出售的机器人中，即使不单独收费。

[非商业使用许可证 1.0（中文）](LICENSE.zh-CN.md) · [English original](../LICENSE)

---

## 贡献者与致谢

本项目由 **DTKJS** 发起并维护，**DeepSeek V4.1 Flash**（DSH）、**GPT-6.3 Astra**（OpenAI Codex）和 **Gemini Neon**（Google Antigravity / 反重力）协助开发。

感谢 M5Stack 和社区成员共同打造了 [StackChan](https://github.com/m5stack/StackChan)。

*一个人，三个助手，一台桌面机器人。*

> 如果 StackChan 在你的桌上亮起来了，也帮你省去了来回切窗口的麻烦，欢迎顺手点个 **Star ⭐** 支持一下！

---

*本项目由社区维护，并非 M5Stack 或任何 AI 平台的官方产品。*

# StackChan AI Companion

**简体中文** · [English](README.en.md)　|　[下载双语套件](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip) · [版本说明](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25) · [连接指南](CONNECTION.md) · [非商业使用许可](LICENSE.zh-CN.md)

让桌面的 M5Stack StackChan 显示 DeepSeek Harness（DSH）、Codex 和 Antigravity 的工作状态。读文件时，机器人戴上眼镜；搜索时，它举起放大镜；运行测试时，屏幕上会出现试管。你可以只安装一款插件，也可以让三款助手共用一台机器人。

![从运行到思考、读取和编程时的眨眼过渡](firmware/preview/blink-30fps.gif)

## 安装指南

1. **请核对硬件。** 本项目适用于 M5Stack StackChan K151（CoreS3、ESP32-S3、16 MiB Flash），电脑端面向 Windows x64。若机器人已安装本版 Neon 蓝牙固件，无需再次刷写。仅更新电脑插件也不需要刷写固件。
2. **选择插件。** 从发布页下载完整套件或所需组件。使用仓库源码安装时，无需再下载插件压缩包。下表列出了两种安装方式对应的目录。
3. **配置连接。** 默认使用 USB 串口。要使用蓝牙（BLE），请先在 Windows 中配对 `StackChan Status`，再按照[连接指南](CONNECTION.md)选择仅蓝牙模式或自动切换模式。
4. **验证状态显示。** 请让助手读取文件，再运行一次测试。屏幕应显示对应的助手名称和活动。切换前台窗口不会改变机器人显示的状态。

| 组件 | 版本与说明 | 从仓库安装 | 从独立包安装 |
|---|---|---|---|
| Codex | [0.3.0 · 安装指南](CODEX.md) | `plugins/stackchan-codex/` | 含 `.agents/` 的解压目录 |
| DeepSeek Harness | [0.5.0 · 安装指南](DSH.md) | `dsh-plugin/` | `stackchan-status/` |
| Antigravity | [0.1.0 · 安装指南](ANTIGRAVITY.md) | `plugins/stackchan-antigravity/` | 解压目录中的 `plugins/stackchan-antigravity/` |
| K151 固件 | [Neon BLE + HUD · 2026.12.25](firmware/README.md) | `firmware/` | 含 `images/` 的解压目录 |

> 若从 `v2026.12.15` 升级并计划使用 Antigravity，请将电脑端桥接与机器人固件一并升级至 `v2026.12.25`，以启用三端按需启停、审批弹窗检测以及 `AGY` / `ANTIGRAVITY` 屏幕显示（固件支持保留蓝牙配对的局部升级）。

> **刷写前请备份。** 整片写入会覆盖原有固件、设置和蓝牙配对信息。主程序和动画补充帧已在 K151 上运行；重新组装的整片镜像已通过离线校验，尚未单独进行整片刷写测试。请先阅读[固件指南](firmware/README.md)。

## 连接与自动切换

| 连接模式 | `transport` | 工作方式 |
|---|---|---|
| 仅 USB（默认） | `serial` | 通过 USB 数据线连接，不启用蓝牙传输。 |
| 仅蓝牙 | `ble` | 通过已配对的低功耗蓝牙设备传输。需配置 `bleAddress`。 |
| 自动切换 | `auto` | 优先使用 USB。串口不可用时尝试已配对的蓝牙设备，USB 恢复后切回。需配置 `bleAddress`。 |

三款插件共用一个本地桥接程序。配置按需启动后，打开 DSH、Codex 或 Antigravity 任一桌面应用即可启动桥接；三款应用都完全退出后，桥接通常会在约 3 秒后关闭。最小化到系统托盘不等于退出。

同时使用多个助手时，需要用户处理的请求优先于进行中的工作，工作又优先于完成或错误提示。同一优先级下，显示最近更新的助手。机器人仅提示审批请求，不会执行批准操作。

## 24 种表情

![Neon 系列 24 种表情，按基础状态、细分活动和设备状态排列](firmware/preview/firmware-preview.png)

| 类型 | 屏幕状态 |
|---|---|
| 10 种基础状态 | `IDLE` · `THINKING` · `READING` · `SEARCHING` · `CODING` · `RUNNING` · `WAITING` · `DONE` · `ERROR` · `OTHER` |
| 10 种细分活动 | `PLANNING` · `WEBSEARCHING` · `ANALYZING` · `REVIEWING` · `CHECKING` · `TESTING` · `DEBUGGING` · `BUILDING` · `RESPONDING` · `COMPACTING` |
| 4 种设备状态 | `BOOT` · `OFFLINE` · `SLEEP` · `WAKING` |

动画目标帧率为 30 FPS，常规表情通过约 240 毫秒的眨眼动作切换。机器人还会通过灯光、声音和头部动作提示状态变化。

表情由实际事件触发，不会定时轮播。DSH 0.5.0 暂不区分分析、审阅和检查这三种活动；Codex 的内置网页搜索和回复阶段可能需要[可选事件源](OPTIONAL-EVENTS.md)。Antigravity 通过原生生命周期 Hook 发送 `AGY` 来源，并支持计划、分析、读取、编程、测试、构建、调试和等待输入等细分状态。无法判断具体活动时，屏幕会保留基础状态。

## 数据与隐私

插件向本机 `127.0.0.1:47653/event` 发送来源、会话 ID 的 SHA-256 哈希、状态和可选的固定标签。桥接程序将选中的状态发送给机器人，不将原始命令或对话正文发送给设备。桌面模式可在本机读取匹配会话的新活动标题，并检测可见的审批控件。可选的遥测输入涉及更多数据，启用前请阅读[隐私说明](OPTIONAL-EVENTS.md)。

## 开发与验证

- [文件校验与离线测试](DEVELOPMENT.md) · [固件构建](firmware/README.md) · [版本说明](RELEASE-NOTES.md) · [Antigravity 安装](ANTIGRAVITY.md)
- [状态编码](bridge/events.py) · [表情映射](firmware/StackChanStatus/neon_state.h) · [第三方组件声明](firmware/licenses/README.md)

## 非商业使用许可

希望 StackChan 也能来到你的桌面上。你可以直接用这 **24 种 Neon 表情**，也可以改动画、改代码，接入自己喜欢的助手。**非商业使用免费，无需单独申请，也不必公开自用的修改。**

- **免费分享**：分享原版或修改版时，请保留版权声明和 DTKJS 署名，附上项目链接和许可全文，注明改动，并对项目内容及其改编部分沿用同一许可。
- **禁止商用**：不得出售固件、插件或素材，不得收费代刷，也不得将它们预装到出售的机器人中，即使不单独收费。

本许可涵盖 DTKJS 有权授权的代码、固件、插件、桥接程序、文档、动画及音效。[第三方组件](firmware/licenses/README.md)仍按各自的许可证使用。

[非商业使用许可证 1.0（中文）](LICENSE.zh-CN.md) · [English original](LICENSE)

## 贡献者与致谢

本项目由 **DTKJS** 发起并维护，**DeepSeek V4.1 Flash**（DSH）、**GPT-6.3 Astra**（OpenAI Codex）和 **Gemini Neon**（Google Antigravity / 反重力）协助开发。

感谢 M5Stack 和社区成员共同打造了 [StackChan](https://github.com/m5stack/StackChan)。

*一个人，三个助手，一台桌面机器人。*

---

本项目由社区维护，并非设备厂商或 AI 平台的官方产品。

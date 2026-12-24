# StackChan Neon · v2026.12.25

**简体中文** · [English](RELEASE-NOTES.en.md)　|　[GitHub 发布页](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25)

适用于 Windows x64 和 M5Stack StackChan K151（ESP32-S3、16 MiB Flash）。支持 **DeepSeek Harness（DSH 0.5.0）**、**Codex（0.3.0）** 与 **Antigravity（0.1.0）** 三款助手独立使用，或共用一个按需启停的本地桥接程序。Neon 固件支持 24 种表情，目标帧率为 30 FPS。

## 相对 `v2026.12.15` 的主要更新

- **新增 Antigravity 插件（`stackchan-antigravity` 0.1.0）**：支持原生生命周期 Hook、零工具按需启动触发器与 18 个互斥状态/表情映射。
- **三端共享桥接与按需启停**：新增 `antigravity` 独立来源，DSH / Codex / Antigravity 任意一端运行即保活桥接，三端全部退出约 3 秒后自动释放串口或蓝牙并退出。
- **Antigravity 审批弹窗检测**：扩展 `codex_approval.dll`（新增 `agy_approval_visible()`），探测 Antigravity 审批按钮与「需要输入」提示并实时切换为 `AGY WAITING`（黄灯 + 提示音）。
- **K151 固件升级**：协议新增 `AGY ` 前缀，主屏气泡支持显示 `AGY`，轻触详情页显示 `ANTIGRAVITY`。
- **许可与文档完善**：补充中英文非商业使用许可（`LICENSE` / `LICENSE.zh-CN.md`）及完整的双语安装说明。

## 下载选择

所有压缩包均内置中英文安装指南、非商业使用许可和文件校验清单；总校验值见发布页的 `SHA256SUMS.txt`。

- **完整套件** `StackChan-Suite-2026.12.25.zip`：包含下方全部四个独立组件压缩包、预览图、中英文连接指南和校验清单。
- **独立组件包**：
  - `stackchan-codex-0.3.0.zip`：Codex 0.3.0 插件、本地插件市场、三端桥接、`codex_approval.dll` 和按需启动脚本。
  - `stackchan-plugin-0.5.0.zip`：DSH 0.5.0 插件与三端桥接（含中英文设置页）。
  - `stackchan-antigravity-0.1.0.zip`：Antigravity 0.1.0 插件、三端桥接和 `codex_approval.dll`。
  - `stackchan-k151-neon-ble-hud-2026.12.25.zip`：支持 `AGY` / `ANTIGRAVITY` 显示的固件源码、整片镜像、局部升级文件与刷写指南。

## 安装与升级要点

- **请核对硬件并先备份。** 仅使用 DSH + Codex 且已安装 `v2026.12.15` 固件的用户可按需升级；需要显示 `AGY` 气泡和 `ANTIGRAVITY` 详情页时，请升级至本版固件（可在确认分区表一致且从 `ota_0` 启动后，使用局部升级仅刷新主程序以保留蓝牙配对）。
- 默认使用 USB 串口（`serial`）。仅蓝牙模式（`ble`）与自动切换模式（`auto`）都需要先配对 `StackChan Status` 并填写 `bleAddress`。
- 同时使用多款插件时，请将 `workspacePath`（DSH）与 `STACKCHAN_WORKSPACE`（Antigravity）指向包含 `bridge/` 和 `.build/` 的仓库根目录，或解压后的 Codex / Antigravity 独立包根目录。详见[连接指南](CONNECTION.md)。

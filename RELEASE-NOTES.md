# StackChan Neon · v2026.12.15

**简体中文** · [English](RELEASE-NOTES.en.md)　|　[GitHub 发布页](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.15)

适用于 Windows x64 和 M5Stack StackChan K151（ESP32-S3、16 MiB Flash）。Codex 0.3.0 与 DeepSeek Harness 0.5.0 插件可独立安装，也可以共用一个按需启动的桥接程序。Neon 固件支持 24 种表情，目标帧率为 30 FPS。具体表情取决于应用提供的事件。

## 下载选择

- **中英文完整套件** `StackChan-Suite-2026.12.15-zh-en.zip` 包含两个插件和固件的独立压缩包、中英文安装指南和校验清单。DSH 插件设置页支持中英文。固件、通信协议和状态识别逻辑与原版相同。校验值见 `SHA256SUMS-zh-en.txt`。
- **原始发布文件**：`StackChan-Suite-2026.12.15.zip`、`stackchan-codex-0.3.0.zip`、`stackchan-plugin-0.5.0.zip` 和 `stackchan-k151-neon-ble-hud-2026.12.15.zip` 均保留，校验值见原版 `SHA256SUMS.txt`。如需中英文指南，请使用双语套件或仓库文档。

## 安装要点

- **请核对硬件。** 已安装本版固件的用户无需重新刷写。整片写入会覆盖原固件、设置和蓝牙配对记录，请先备份。主程序与补充帧已在设备上运行，重新组装的整片镜像仅通过离线校验，尚未单独刷写测试。
- 默认使用 USB 串口（`serial`）。仅蓝牙模式（`ble`）与自动切换模式（`auto`）都需要先配对 `StackChan Status` 并填写 `bleAddress`。`auto` 优先使用 USB，串口不可用时尝试蓝牙连接。
- 同时使用两款插件时，请将 `workspacePath` 指向包含 `bridge/` 和 `.build/` 的仓库根目录或 Codex 独立包根目录。详见[连接指南](CONNECTION.md)。

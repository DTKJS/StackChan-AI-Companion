# StackChan Neon · 2026.12.15

面向 M5Stack StackChan K151 的 Windows 双端状态显示套件。支持 Codex、DeepSeek Harness、USB 优先与已配对 BLE 回退。两端使用同一个按需启动的桥接。

- 完整套件：`StackChan-Suite-2026.12.15.zip`（三个独立包、中文安装指引与校验清单）。
- 仅 Codex：`stackchan-codex-0.3.0.zip`。
- 仅 DSH：`stackchan-plugin-0.5.0.zip`。
- 仅固件：`stackchan-k151-neon-ble-hud-2026.12.15.zip`（源码、整片镜像和局部升级组件）。

**已有同版固件不必重刷。** 仅适配 ESP32-S3 / 16 MiB 的 K151，整片写入会清除原数据与配对记录，务必先备份。应用和补充帧已在设备上使用；重新组装的整片镜像通过离线校验，未单独刷机验收。目标 30 FPS，24 种表情，实际显示取决于宿主提供的信号。

解压后先读 README。下载文件可对照 `SHA256SUMS.txt` 核验。如同时安装两个插件，请将 `workspacePath` 指向含共享桥接的 Codex 包根目录。

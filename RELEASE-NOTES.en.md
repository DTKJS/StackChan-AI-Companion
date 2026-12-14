# StackChan Neon · v2026.12.15

[简体中文](RELEASE-NOTES.md) · **English**　|　[GitHub release](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.15)

For Windows x64 and M5Stack StackChan K151 (ESP32-S3, 16 MiB flash). The Codex 0.3.0 and DeepSeek Harness 0.5.0 plugins can run independently or share one on-demand bridge. The Neon firmware supports 24 expressions and targets 30 FPS. Available expressions depend on the events reported by each app.

## Downloads

- **Chinese and English suite:** `StackChan-Suite-2026.12.15-zh-en.zip` contains three component ZIPs, installation guides in both languages, and checksums. The DSH plugin settings page supports Chinese and English. Firmware, the communication protocol, and activity detection are unchanged from the original release. Use `SHA256SUMS-zh-en.txt` for this suite.
- **Original downloads:** `StackChan-Suite-2026.12.15.zip`, `stackchan-codex-0.3.0.zip`, `stackchan-plugin-0.5.0.zip`, and `stackchan-k151-neon-ble-hud-2026.12.15.zip` remain available with their original `SHA256SUMS.txt`. For guides in both languages, use the bilingual suite or repository documentation.

## Installation notes

- **Check your hardware.** If your device already runs this firmware, you do not need to flash it again. Back up first: a full flash overwrites firmware, settings, and Bluetooth bonds. The application and additional frames have run on the device. The assembled full image has passed offline checks but has not been flashed as a single image.
- USB serial (`serial`) is the default. Both Bluetooth-only mode (`ble`) and automatic switching (`auto`) require pairing with `StackChan Status` and setting `bleAddress`. Automatic mode prefers USB and tries Bluetooth when the serial port is unavailable.
- When using both plugins, set `workspacePath` to the repository root or Codex package root containing `bridge/` and `.build/`. See the [connection guide](CONNECTION.en.md).

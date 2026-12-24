# StackChan Neon · v2026.12.25

[简体中文](RELEASE-NOTES.md) · **English**　|　[GitHub release](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25)

For Windows x64 and M5Stack StackChan K151 (ESP32-S3, 16 MiB flash). Supports **DeepSeek Harness (DSH 0.5.0)**, **Codex (0.3.0)**, and **Antigravity (0.1.0)** independently or sharing one on-demand local bridge. The Neon firmware supports 24 expressions and targets 30 FPS.

## What's new since `v2026.12.15`

- **Antigravity plugin (`stackchan-antigravity` 0.1.0):** Native lifecycle hooks, a zero-tool on-demand launcher, and 18 mutually exclusive state/expression mappings.
- **Three-assistant bridge and lifecycle:** Adds an isolated `antigravity` source. The bridge stays alive while any of DSH, Codex, or Antigravity is running and exits about three seconds after all three have quit.
- **Antigravity approval prompt detection:** Extends `codex_approval.dll` (`agy_approval_visible()`) to detect visible Antigravity approval controls and "Needs input" indicators, switching the robot to `AGY WAITING`.
- **K151 firmware update:** Adds the `AGY ` protocol prefix, displaying `AGY` in the main bubble and `ANTIGRAVITY` on the touch detail page.
- **License and bilingual docs:** Adds the Non-Commercial License 1.0 (`LICENSE` / `LICENSE.zh-CN.md`) and updated Chinese/English guides across all components.

## Downloads

Every archive includes Chinese and English installation guides, the non-commercial license, and an inner checksum manifest. Use the release `SHA256SUMS.txt` to verify downloaded archives.

- **Complete suite:** `StackChan-Suite-2026.12.25.zip` contains all four component ZIPs below, preview images, bilingual connection guides, and checksums.
- **Individual component ZIPs:**
  - `stackchan-codex-0.3.0.zip`: Codex 0.3.0 plugin, local plugin marketplace, three-assistant bridge, `codex_approval.dll`, and on-demand launch script.
  - `stackchan-plugin-0.5.0.zip`: DSH 0.5.0 plugin with bilingual Settings UI and three-assistant bridge.
  - `stackchan-antigravity-0.1.0.zip`: Antigravity 0.1.0 plugin, three-assistant bridge, and `codex_approval.dll`.
  - `stackchan-k151-neon-ble-hud-2026.12.25.zip`: Firmware source, full image, partial-update binaries with `AGY` / `ANTIGRAVITY` display support, and flashing guides.

## Installation and upgrade notes

- **Check your hardware and back up first.** If you already run `v2026.12.15` firmware and plan to use Antigravity, upgrade the firmware to show `AGY` and `ANTIGRAVITY` (partial updates preserve Bluetooth bonds once you verify the partition table and `ota_0` boot slot).
- USB serial (`serial`) is the default. Both Bluetooth-only (`ble`) and automatic (`auto`) modes require pairing with `StackChan Status` and setting `bleAddress`.
- When sharing one bridge across multiple assistants, point `workspacePath` (DSH) and `STACKCHAN_WORKSPACE` (Antigravity) to the same repository root or extracted Codex/Antigravity package root containing `bridge/` and `.build/`. See the [connection guide](CONNECTION.en.md).

# StackChan AI Companion

[简体中文](README.md) · **English**　|　[Download the bilingual suite](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip) · [Release notes](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25) · [Connection guide](CONNECTION.en.md) · [Non-commercial license](LICENSE)

See what DeepSeek Harness (DSH), Codex, and Antigravity are doing on your M5Stack StackChan. Your robot puts on glasses when an assistant reads a file, raises a magnifying glass during a search, and shows a test tube while tests run. Install one plugin or share one robot between all three assistants.

![A blink between running, thinking, reading, and coding](firmware/preview/blink-30fps.gif)

## Installation

1. **Check your hardware.** This project targets the M5Stack StackChan K151 (CoreS3, ESP32-S3, 16 MiB flash) and Windows x64. Skip flashing if your robot already runs this Neon Bluetooth build. Updating a desktop plugin alone does not require a firmware update.
2. **Choose your plugins.** Download the suite or individual components from the release page. If you are installing from a checkout, you do not need the plugin ZIPs. Use the directories in the table below.
3. **Set up the connection.** USB serial is the default. For Bluetooth Low Energy (BLE), pair `StackChan Status` in Windows, then follow the [connection guide](CONNECTION.en.md) to select Bluetooth only or automatic switching.
4. **Check the display.** Ask an assistant to read a file and then run a test. Look for the assistant’s name and the corresponding activity. Switching windows alone does not change the display.

| Component | Version and guide | From the repository | From a component ZIP |
|---|---|---|---|
| Codex | [0.3.0 · Installation](CODEX.en.md) | `plugins/stackchan-codex/` | Extracted folder containing `.agents/` |
| DeepSeek Harness | [0.5.0 · Installation](DSH.en.md) | `dsh-plugin/` | `stackchan-status/` |
| Antigravity | [0.1.0 · Installation](ANTIGRAVITY.en.md) | `plugins/stackchan-antigravity/` | `plugins/stackchan-antigravity/` in the extracted folder |
| K151 firmware | [Neon BLE + HUD · 2026.12.25](firmware/README.en.md) | `firmware/` | Extracted folder containing `images/` |

> If you are upgrading from `v2026.12.15` to use Antigravity, update both the desktop bridge and the K151 firmware to `v2026.12.25` for three-app on-demand lifecycle, approval prompt detection, and `AGY` / `ANTIGRAVITY` display support (partial firmware updates preserve Bluetooth bonds).

> **Back up your robot before flashing.** A full flash overwrites firmware, settings, and Bluetooth bonds. The application and additional animation frames have run on a K151. The assembled full image has passed offline checks but has not been flashed to a device as a single image. Read the [firmware guide](firmware/README.en.md) before proceeding.

## Connections and automatic switching

| Connection mode | `transport` | Behavior |
|---|---|---|
| USB only (default) | `serial` | Uses a USB data cable. The bridge does not send updates over Bluetooth. |
| Bluetooth only | `ble` | Uses a paired BLE device. Requires `bleAddress`. |
| Automatic | `auto` | Prefers USB, tries the paired BLE device when the serial port is unavailable, and switches back when USB recovers. Requires `bleAddress`. |

All three plugins use one local bridge. Once on-demand startup is configured, opening DSH, Codex, or Antigravity starts the bridge. It normally exits about three seconds after all three apps have quit. Minimizing an app to the system tray does not count as quitting.

When multiple assistants are active, requests for user input take priority over ongoing work. Ongoing work takes priority over completion and error notifications. Ties go to the assistant with the most recent update. The robot indicates an approval request but cannot approve it.

## 24 expressions

![The 24 Neon expressions, grouped by basic state, detailed activity, and device state](firmware/preview/firmware-preview.png)

| Category | Display states |
|---|---|
| 10 basic states | `IDLE` · `THINKING` · `READING` · `SEARCHING` · `CODING` · `RUNNING` · `WAITING` · `DONE` · `ERROR` · `OTHER` |
| 10 detailed activities | `PLANNING` · `WEBSEARCHING` · `ANALYZING` · `REVIEWING` · `CHECKING` · `TESTING` · `DEBUGGING` · `BUILDING` · `RESPONDING` · `COMPACTING` |
| 4 device states | `BOOT` · `OFFLINE` · `SLEEP` · `WAKING` |

Animations target 30 FPS. Most expressions transition with a blink lasting about 240 ms. Lights, sounds, and head movements also signal changes in activity.

Expressions follow events rather than cycling on a timer. DSH 0.5.0 does not report analysis, review, or checking as separate activities. Built-in web search and response streaming in Codex may require [optional event sources](OPTIONAL-EVENTS.en.md). Antigravity uses native lifecycle hooks and supports detailed planning, analysis, reading, coding, testing, building, debugging, and waiting-for-input states. If a specific activity cannot be identified, the basic state remains visible.

## Data and privacy

Plugins send the source, a SHA-256 hash of the session ID, a state, and an optional fixed label to `127.0.0.1:47653/event` on your computer. The bridge forwards the selected state to the robot, not raw commands or conversations. In desktop mode it can read new activity titles for matching sessions locally and detect visible approval controls. Optional telemetry includes more data; read the [privacy notes](OPTIONAL-EVENTS.en.md) before enabling it.

## Development and verification

- [Checksums and offline tests](DEVELOPMENT.en.md) · [Firmware build](firmware/README.en.md) · [Release notes](RELEASE-NOTES.en.md) · [Antigravity installation](ANTIGRAVITY.en.md)
- [State codes](bridge/events.py) · [Expression mapping](firmware/StackChanStatus/neon_state.h) · [Third-party notices](firmware/licenses/README.en.md)

## Non-commercial license

Make StackChan your own. Use any of the **24 Neon expressions** as they are, change the animations or code, or connect another assistant. **Non-commercial use is free.** You don't need to ask for permission or publish private changes.

- **Sharing:** Share originals or modifications for free. Keep the copyright notices, credit DTKJS, and include the project link and full license. Describe your changes and use the same license for the project materials and adaptations.
- **No commercial use:** Don't sell the firmware, plugins, or assets, charge for flashing, or preinstall them on robots for sale, even at no separate charge.

The license covers the code, firmware, plugins, bridge, documentation, animations, and sounds that DTKJS has the right to license. [Third-party components](firmware/licenses/README.en.md) retain their own licenses.

[Non-Commercial License 1.0](LICENSE) · [中文译文](LICENSE.zh-CN.md)

## Contributors and acknowledgments

Created and maintained by **DTKJS**, with development assistance from **DeepSeek V4.1 Flash** (via DSH), **GPT-6.3 Astra** (via OpenAI Codex), and **Gemini Neon** (via Google Antigravity).

Thanks to M5Stack and the community for creating [StackChan](https://github.com/m5stack/StackChan) together.

*One human, three assistants, one little desktop companion.*

---

This community project is not an official product of the device manufacturer or AI platforms.

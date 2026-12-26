<div align="center">

# StackChan AI Companion

**Is your AI coding agent still working, or waiting for your approval? Glance at your desk instead of alt-tabbing.**

**English** · [简体中文](docs/README.zh-CN.md) · [日本語](docs/README.ja.md)

[![Release](https://img.shields.io/github/v/release/DTKJS/StackChan-AI-Companion?style=flat-square&color=38d9ff)](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25)
[![Hardware](https://img.shields.io/badge/Hardware-M5Stack%20StackChan%20K151-1e293b?style=flat-square&logo=espressif&logoColor=white)](firmware/README.en.md)
[![Agents](https://img.shields.io/badge/Agents-Codex%20%7C%20DSH%20%7C%20Antigravity-7c3aed?style=flat-square)](#manual-installation)
[![Transport](https://img.shields.io/badge/Transport-USB%20%26%20BLE%20Auto--Switch-10b981?style=flat-square)](docs/CONNECTION.en.md)
[![License](https://img.shields.io/badge/License-Non--Commercial%201.0-f59e0b?style=flat-square)](LICENSE)

[Download Complete Suite (v2026.12.25)](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip) · [Release Notes](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25) · [Connection Guide](docs/CONNECTION.en.md) · [Agent Setup (`AGENTS.md`)](AGENTS.md)

<br>

![StackChan AI Companion live desktop expressions for DSH, Codex, and Antigravity](firmware/preview/hero-demo.gif)

</div>

Turn your **M5Stack StackChan K151** into a live desk status companion for **DeepSeek Harness (DSH)**, **OpenAI Codex**, and **Google Antigravity**. When an assistant reads a file, your robot puts on glasses; when it searches, it raises a magnifying glass; when tests run, two green test tubes bubble; when it needs your approval, it tilts its head, flashes amber, and chimes so you know right away.

---

## Highlights

- **Three assistants, one robot:** Share one StackChan across **Codex**, **DSH**, and **Antigravity** (or use just one). Approval/input prompts always take priority over background work, and the shared local bridge starts on demand and exits cleanly ~3 s after all apps close.
- **24 expressive Neon animations at 30 FPS:** Smooth ~240 ms blink transitions, reactive RGB lighting, head gestures, and sound cues.
- **USB & Bluetooth LE (BLE) auto-switching:** Uses USB serial by default, supports BLE-only mode, or prefers USB and seamlessly falls back to paired BLE when unplugged.
- **Always-plugged battery protection:** When an AXP2101 PMIC is detected, the firmware caps the charge cutoff voltage at **4.0 V** (keeping the battery around 75%–80%) to prevent long-term desk overcharging.
- **Local-only privacy by design:** Plugins only send a source name, a SHA-256 hashed session ID, a fixed state code, and an optional short label to `127.0.0.1:47653/event`—never prompts, source code, or command outputs.

---

## Quick Setup with Your AI Agent

Using Codex, Antigravity, Claude Code, or another coding agent? Paste this prompt and let your agent configure the local bridge and plugins for you following [`AGENTS.md`](AGENTS.md):

```text
Clone https://github.com/DTKJS/StackChan-AI-Companion and follow AGENTS.md to set up StackChan AI Companion on this Windows x64 machine for my installed AI assistant(s) (Codex / DSH / Antigravity). Install the Python bridge dependencies, configure the plugin(s), verify everything with offline tests and `--preview` mode, and ask me before flashing any firmware or changing existing personal config files.
```

> **Don't have a StackChan K151 yet?** You can still run the desktop preview (`python -B bridge/bridge.py --preview`) or connect your own custom agent / ESP32 display via the simple local JSON API (`POST http://127.0.0.1:47653/event`).

---

## Manual Installation

1. **Check your hardware.** Targets **M5Stack StackChan K151** (CoreS3, ESP32-S3, 16 MiB flash) and **Windows x64**. Skip flashing if your robot already runs `v2026.12.25`.
2. **Choose your components.** Download the [complete suite](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip) or individual archives from [Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25), or install directly from a repository checkout using the table below.
3. **Configure USB or BLE.** USB serial is the default. For Bluetooth or automatic switching, pair `StackChan Status` in Windows and follow the [Connection Guide](docs/CONNECTION.en.md).
4. **Verify live status.** Ask an assistant to read a file and run a test—your StackChan should switch expressions automatically without switching windows.

| Component | Version & Guide | From Repository | From Release ZIP / M5Burner |
|---|---|---|---|
| **Codex** | [0.3.0 · Installation](docs/CODEX.en.md) | `plugins/stackchan-codex/` | Extracted folder containing `.agents/` |
| **DeepSeek Harness** | [0.5.0 · Installation](docs/DSH.en.md) | `dsh-plugin/` | `stackchan-status/` |
| **Antigravity** | [0.1.0 · Installation](docs/ANTIGRAVITY.en.md) | `plugins/stackchan-antigravity/` | `plugins/stackchan-antigravity/` in the extracted folder |
| **K151 Firmware** | [Neon BLE + HUD · 2026.12.25](firmware/README.en.md) | `firmware/StackChanStatus/` (source) | Prebuilt `.bin` in [Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) or **M5Burner** |

> **Upgrading from `v2026.12.15`?** Update both the desktop bridge and K151 firmware to `v2026.12.25` to unlock Antigravity (`AGY` / `ANTIGRAVITY`) display support and approval prompt detection. Partial firmware updates preserve Bluetooth bonds.
>
> **Back up before flashing.** A full flash overwrites firmware, settings, and Bluetooth bonds. Read the [Firmware Guide](firmware/README.en.md) first.

---

## Connections & Priority

| Connection Mode | `transport` | Behavior |
|---|---|---|
| **USB only** (default) | `serial` | Uses a USB data cable; Bluetooth is not used. |
| **Bluetooth only** | `ble` | Uses a paired BLE device (`bleAddress` required). |
| **Automatic** | `auto` | Prefers USB, falls back to paired BLE when unplugged, and switches back when USB returns (`bleAddress` required). |

When multiple assistants are active simultaneously, **requests for user input (`WAITING`)** override ongoing work, and ongoing work overrides completion/error notices. The robot alerts you visually and audibly, while approval always stays safely on your computer.

---

## 24 Neon Expressions

![The 24 Neon expressions, grouped by basic state, detailed activity, and device state](firmware/preview/firmware-preview.png)

| Category | States |
|---|---|
| **10 basic states** | `IDLE` · `THINKING` · `READING` · `SEARCHING` · `CODING` · `RUNNING` · `WAITING` · `DONE` · `ERROR` · `OTHER` |
| **10 detailed activities** | `PLANNING` · `WEBSEARCHING` · `ANALYZING` · `REVIEWING` · `CHECKING` · `TESTING` · `DEBUGGING` · `BUILDING` · `RESPONDING` · `COMPACTING` |
| **4 device states** | `BOOT` · `OFFLINE` · `SLEEP` · `WAKING` |

---

## Privacy, Development & Verification

- **Privacy:** Only the source, SHA-256 hashed session ID, fixed state, and optional short label travel to `127.0.0.1:47653/event`. Read [Optional Events & Privacy](docs/OPTIONAL-EVENTS.en.md) before enabling optional Codex telemetry.
- **Verification & source map:** [Checksums & Offline Tests](docs/DEVELOPMENT.en.md) · [Firmware Build](firmware/README.en.md) · [State Codes](bridge/events.py) · [Expression Mapping](firmware/StackChanStatus/neon_state.h) · [Third-Party Notices](firmware/licenses/README.en.md)

---

## Non-Commercial License

Make StackChan your own. Use all **24 Neon expressions** as they are, customize the animations or code, or connect your favorite assistant. **Non-commercial use is free**, with no permission needed and no obligation to publish private changes.

- **Sharing:** Share originals or modifications for free while keeping copyright notices, crediting DTKJS, including the project link and license text, noting changes, and keeping the same license.
- **No commercial use:** Do not sell the firmware, plugins, or assets, charge for flashing, or preinstall them on robots for sale.

[Non-Commercial License 1.0](LICENSE) · [中文译文](docs/LICENSE.zh-CN.md)

---

## Contributors & Acknowledgments

Created and maintained by **DTKJS**, with development assistance from **DeepSeek V4.1 Flash** (via DSH), **GPT-6.3 Astra** (via OpenAI Codex), and **Gemini Neon** (via Google Antigravity).

Thanks to M5Stack and the community for creating [StackChan](https://github.com/m5stack/StackChan) together.

*One human, three assistants, one little desktop companion.*

> If StackChan has found a home on your desk and saved you from alt-tabbing, please consider giving this repository a **Star ⭐** — it helps more StackChan and AI-coding builders discover the project!

---

*This community project is not an official product of M5Stack or any AI platform.*

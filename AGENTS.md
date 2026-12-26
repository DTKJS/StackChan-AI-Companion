# AGENTS.md — Setup & Verification Guide for Coding Agents

This file helps AI coding agents (Codex, Antigravity, Claude Code, Cursor, etc.) accurately install, configure, and verify **StackChan AI Companion** on a user's **Windows x64** machine without guesswork.

## Safety & Scope Rules

- **Never flash hardware without explicit user confirmation** and a verified 16 MiB flash backup first (see `firmware/README.en.md`).
- **Never overwrite an existing `%USERPROFILE%\.dsh\stackchan-status.json`** without backing it up or confirming field edits with the user.
- **Never transmit prompts, code, Bluetooth addresses, pairing PINs, or local paths** outside the user's machine.
- **Stay strictly within the user's requested setup scope**—do not perform unrelated account, network, or GitHub actions on the user's behalf.

---

## Repository Map

| Path | Role |
|---|---|
| `bridge/` | Shared local HTTP-to-USB/BLE bridge (`127.0.0.1:47653/event`, `--desktop` on-demand lifecycle for DSH + Codex + Antigravity). |
| `plugins/stackchan-codex/` | Codex plugin (`0.3.0`, lifecycle hooks + local marketplace at `.agents/plugins/marketplace.json`). |
| `dsh-plugin/` | DeepSeek Harness plugin (`0.5.0`, bundled copy of `bridge/` + bilingual Settings UI). |
| `plugins/stackchan-antigravity/` | Antigravity plugin (`0.1.0`, lifecycle hooks + zero-tool launcher + `skills/stackchan-control/`). |
| `tools/` | `codex_approval.cpp` (Windows UIA approval detector for Codex & Antigravity), `build-approval.ps1`, `install-codex-launch.ps1`. |
| `.build/codex_approval.dll` | Prebuilt x64 approval detector DLL loaded by `bridge/display.py`. |
| `firmware/` | K151 ESP32-S3 Neon BLE + HUD sketch source (`StackChanStatus/`), licenses, and `build_image.py` (prebuilt `.bin` images live in GitHub Releases & M5Burner). |
| `docs/` | Multilingual setup guides (`CODEX`, `DSH`, `ANTIGRAVITY`, `CONNECTION`, `DEVELOPMENT`, `OPTIONAL-EVENTS`, `README.zh-CN.md`, `README.ja.md`). |
| `tests/` | Offline Python (`test_*.py`), Node (`dsh.test.mjs`), and C++ (`*_test.cpp`) test suites. |

---

## Step 1: Locate a Real Python 3.11+ Runtime (Windows Pitfall)

On Windows, `python.exe` on `PATH` is often the Microsoft Store alias stub and will fail. Before running `pip` or tests, resolve a real interpreter in this priority order:

1. Codex bundled Python (if installed): `$HOME\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe`
2. Python Launcher: `py -3.12` or `py -3`
3. User-provided interpreter path

Verify with `& $py -V`.

---

## Step 2: Install Bridge Dependencies

Run from the repository root (`$repo`):

```powershell
# USB serial support (required)
& $py -m pip install -r bridge/requirements.txt

# Bluetooth LE support (optional, required for transport = "ble" or "auto")
& $py -m pip install -r bridge/requirements-ble.txt
```

If setting up Codex with its bundled runtime (recommended in `docs/CODEX.en.md`), install into `.build/python` and `.build/ble-python`:

```powershell
& $py -m pip install --target .build/python -r bridge/requirements.txt
& $py -m pip install --target .build/ble-python -r bridge/requirements-ble.txt
```

---

## Step 3: Configure the User's Assistant(s)

Ask the user which assistant(s) they use (or detect installed apps), then follow the matching guide:

### A. Antigravity (`plugins/stackchan-antigravity/`)
1. Copy or link `plugins/stackchan-antigravity/` into Antigravity's plugin directory (`%USERPROFILE%\.gemini\config\plugins\stackchan-antigravity\`).
2. Point the plugin to this checkout via Windows user environment variable:
   ```powershell
   [Environment]::SetEnvironmentVariable('STACKCHAN_WORKSPACE', (Get-Location).Path, 'User')
   ```
3. Restart Antigravity so hooks and the zero-tool launcher activate. See `docs/ANTIGRAVITY.en.md`.

### B. Codex (`plugins/stackchan-codex/`)
1. From the repo root, register the local marketplace and plugin:
   ```powershell
   codex plugin marketplace add .
   codex plugin add stackchan-codex@stackchan-local
   ```
2. Remind the user to review and trust the plugin hooks in Codex Settings or `/hooks`.
3. Optionally register the on-demand desktop bridge launcher (after user confirmation):
   ```powershell
   .\tools\install-codex-launch.ps1
   ```
   See `docs/CODEX.en.md`.

### C. DeepSeek Harness (`dsh-plugin/`)
1. In DSH Desktop → Plugin Manager, install the local directory path `<repo>/dsh-plugin`.
2. Configure `%USERPROFILE%\.dsh\stackchan-status.json` (UTF-8 without BOM) with `comPort` / `transport` (`serial`, `ble`, or `auto`), `pythonPath`, and `workspacePath` pointing to `<repo>`. See `docs/DSH.en.md` and `docs/CONNECTION.en.md`.

---

## Step 4: Verify Without Touching Hardware

1. **Run offline tests** (no hardware or real COM port required):
   ```powershell
   & $py -B -X utf8 -m unittest discover -s tests -p 'test_*.py'
   ```
2. **Test the loopback bridge in preview mode** (no robot required):
   - Terminal 1: `& $py -B bridge/bridge.py --preview`
   - Terminal 2: `& $py -B bridge/bridge.py --demo`
   Confirm states (`THINKING`, `READING`, `CODING`, `WAITING`, `DONE`) print cleanly on Terminal 1, then stop preview mode with `Ctrl+C`.
3. **If the user has a StackChan K151 connected over USB:**
   - Check ports with `& $py -B -m serial.tools.list_ports`
   - Confirm `%USERPROFILE%\.dsh\stackchan-status.json` uses the matching `comPort` (and `bleAddress` if `ble`/`auto`).
   - Report setup status and any remaining manual steps (such as trusting Codex hooks or pairing `StackChan Status` in Windows Bluetooth settings) clearly to the user.

---

## Custom Agent Integration (Local HTTP API)

Any third-party tool or custom agent can drive StackChan by posting JSON to `http://127.0.0.1:47653/event`:

```json
{
  "source": "antigravity",
  "session": "<64-char sha256 hex>",
  "state": "coding",
  "label": "CODING"
}
```

Valid `source` values: `"dsh"`, `"codex"`, `"antigravity"`. Valid `state` values: `"idle"`, `"thinking"`, `"reading"`, `"searching"`, `"coding"`, `"running"`, `"waiting"`, `"done"`, `"error"`, `"other"`.

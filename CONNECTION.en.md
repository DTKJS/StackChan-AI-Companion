# Connect StackChan over USB or Bluetooth LE

[简体中文](CONNECTION.md) · **English**

DSH and Codex share the bridge configuration; Antigravity uses plugin environment variables to point to the same repository. Both the DSH and Codex-only configurations use `%USERPROFILE%\.dsh\stackchan-status.json`; you do not need to install DSH for Codex. You can open `%USERPROFILE%` directly in Windows File Explorer.

## 1. Choose a connection mode

| `transport` | Mode | Required settings |
|---|---|---|
| `serial` | USB only (default) | `comPort`: the actual port in Device Manager |
| `ble` | Bluetooth only | `bleAddress`: the Bluetooth address on the robot’s status screen |
| `auto` | Automatic switching, USB preferred | Both `comPort` and `bleAddress` |

**USB:** Connect a USB data cable and find the robot under **Ports (COM & LPT)** in Windows Device Manager. A charge-only cable cannot carry status updates.

**Bluetooth:** Both `ble` and `auto` require the Bluetooth dependencies and a paired robot. This firmware uses Bluetooth Low Energy (BLE), not Wi-Fi, for status updates.

1. Tap the robot’s screen to open the status page. Note the address after `BT:`. Do not use the USB chip address. If the screen shows `BLE NOT READY`, check the firmware and Bluetooth initialization before proceeding.
2. In Windows Bluetooth settings, add a device and select `StackChan Status`. During pairing, `PAIR PIN` temporarily replaces the address. Enter the code on your computer. Start pairing again if the code expires.
3. Enter the `BT:` address in `bleAddress` after pairing. **Do not save the PIN in the configuration file.**

## 2. Save the configuration

Create the `.dsh` folder and file if needed. Save as **UTF-8 without a BOM** and make sure the filename does not end in `.txt`. If you already have a configuration, back it up and edit the relevant fields in the existing JSON object. Do not append a second object. Replace the sample values below.

**USB only:**

```json
{
  "transport": "serial",
  "comPort": "COM7",
  "bridgePort": 47653,
  "autoStartBridge": true
}
```

**Automatic switching:** Replace both the port and Bluetooth address. For **Bluetooth only**, change `"transport": "auto"` to `"transport": "ble"` and keep a valid `bleAddress`.

```json
{
  "transport": "auto",
  "comPort": "COM7",
  "bleAddress": "AA:BB:CC:DD:EE:FF",
  "bridgePort": 47653,
  "autoStartBridge": true
}
```

## 3. Share one bridge

- **DSH only:** Set `pythonPath` to the full path of the `python.exe` that has the required packages. Normally, leave `workspacePath` unset.
- **Codex only:** The on-demand task uses the Python runtime bundled with Codex. Neither `pythonPath` nor `autoStartBridge` changes that task’s interpreter or enables or disables the task.
- **DSH and Codex together:** Install dependencies as described in the Codex guide. Set `workspacePath` to the repository root or Codex package root containing `bridge/bridge.py` and `.build/`, for example `D:/StackChan`. Set `pythonPath` to the full path of the same runtime’s `python.exe`. This lets DSH use the same bridge, Bluetooth packages, and approval detection helper even when DSH starts first.
- **Add Antigravity:** Install `plugins/stackchan-antigravity/` and set `STACKCHAN_WORKSPACE` to the same repository root, or set `STACKCHAN_BRIDGE_SCRIPT` to the same `bridge/bridge.py`. All three apps share that one bridge process.

Use forward slashes in JSON paths. Enter the actual paths, not `$py`, `$HOME`, or `%USERPROFILE%`. Keep port `47653` unless you need to change it. If you choose another port, set both `bridgePort` and the `STACKCHAN_BRIDGE_PORT` environment variable to that value before opening either app. Environment variables can override the configuration file.

## 4. Verify the connection

Quit all running desktop apps that use the bridge. Wait about three seconds, then reopen an app. If you started the bridge manually, stop it with Ctrl+C in its terminal before restarting. Run only one bridge at a time.

| Check | Expected result |
|---|---|
| Read a file while connected over USB | The robot’s status page shows `USB LIVE` and the main screen shows the reading expression. |
| Use Bluetooth only | The status page shows `BLE LIVE` once the paired device connects. |
| Use automatic switching | With the robot on battery power, disconnect USB. Expect `BLE LIVE` once Bluetooth connects and `USB LIVE` after reconnecting the data cable. Switching takes a moment. |
| The display stays `OFFLINE` | Check the bridge process, serial port availability, pairing, and address. A reachable bridge port does not prove the robot has received a status update. |

After a full flash, remove any stale Windows pairing and pair again. Keep your configuration, Bluetooth address, PIN, logs, and device backups private.

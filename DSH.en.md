# Install the DeepSeek Harness plugin

[简体中文](DSH.md) · **English**　|　[USB and Bluetooth](CONNECTION.en.md)

`stackchan-status` 0.5.0 shows DeepSeek Harness (DSH) session activity on a StackChan K151. It works without Codex. These steps target DSH Desktop on Windows x64. The original plugin was tested with DSH 0.2.2-rc.1.

## 1. Locate the plugin folder

| Source | Folder to select in DSH Desktop |
|---|---|
| Repository checkout | `dsh-plugin/` |
| Standalone DSH ZIP or DSH ZIP inside the suite | The extracted `stackchan-status/` folder |

Choose the directory that directly contains `package.json`, `index.mjs`, `client.js`, and `bridge/`, not the ZIP or its parent directory. Keep the plugin in a permanent location.

## 2. Prepare Python and the configuration file

**DSH only:** Python 3.12 x64 is recommended. Open PowerShell in the plugin directory from step 1. Replace the sample path with the full path to your `python.exe`.

```powershell
$py = 'C:/Python312/python.exe'
& $py -V
& $py -m pip install -r bridge/requirements.txt
```

Bluetooth-only and automatic modes also require the following packages (Python 3.11 or later):

```powershell
& $py -m pip install -r bridge/requirements-ble.txt
```

Use the [connection guide](CONNECTION.en.md) to create or update `%USERPROFILE%\.dsh\stackchan-status.json`. Set `pythonPath` explicitly so the plugin can launch the bridge with `--desktop`. Example for USB only:

```json
{
  "pythonPath": "C:/Python312/python.exe",
  "comPort": "COM7",
  "transport": "serial",
  "bridgePort": 47653,
  "autoStartBridge": true
}
```

**DSH and Codex:** If you installed dependencies following the Codex guide, you do not need to install them again. Point `pythonPath` to the same interpreter. Set `workspacePath` to the repository root or Codex package root containing `bridge/` and `.build/`, not `plugins/stackchan-codex/`.

## 3. Enable the plugin in DSH Desktop

1. Open the desktop plugin manager. Enter the absolute path from step 1 in the package name or address field, then install and enable `stackchan-status`. Installing into the web profile alone does not enable the desktop plugin.
2. Quit and reopen DSH. When `autoStartBridge` is enabled, the plugin checks the local port as DSH starts and launches the bridge if needed. It does not start independently at Windows boot.
3. Open **StackChan Status** in Settings. You can detect and select a USB serial port, set the bridge port and Python path, and choose whether to start the bridge with DSH.
4. Edit `transport`, `bleAddress`, and `workspacePath` in the JSON file. The settings page does not expose these fields. Quit the relevant desktop apps, then reopen the one you need. If Codex or Antigravity launched the bridge, the DSH restart button will not terminate that process.

## 4. Verify the display

Run the self-test in Settings to check the display connection. It temporarily shows sample states and does not test activity classification. For a real check, ask DSH to read a file, search code, edit a file, or run tests.

| DSH activity | Expected state |
|---|---|
| Read a file or fetch a web page | `READING` |
| Search local code or search the web | `SEARCHING` or `WEBSEARCHING` |
| Edit a file or run a general command | `CODING` or `RUNNING` |
| Run tests, build, or debug | `TESTING`, `BUILDING`, or `DEBUGGING` |
| Plan, stream a reply, or compact context | `PLANNING`, `RESPONDING`, or `COMPACTING` |
| Await approval or an answer to an interactive question | `WAITING` |

The plugin classifies DSH events and recognizable commands. Approval records under the `never` policy, a `blocked` end reason alone, and slow operations do not directly trigger the waiting expression. DSH 0.5.0 does not report `ANALYZING`, `REVIEWING`, or `CHECKING` separately.

## Troubleshooting and removal

- **Bridge not running:** Check `pythonPath`, installed packages, and `autoStartBridge`. Without a valid interpreter, the fallback PowerShell launcher may run in USB-only mode and may not stop with the desktop apps.
- **Bridge reachable but robot unresponsive:** Check for `USB LIVE` or `BLE LIVE`, serial port conflicts, pairing, and the Bluetooth address. Logs are in `%USERPROFILE%\.dsh\stackchan-plugin.log`. Remove local paths and device details before sharing.
- **Unexpected settings:** Check `STACKCHAN_COM_PORT`, `STACKCHAN_BRIDGE_PORT`, `STACKCHAN_TRANSPORT`, `STACKCHAN_BLE_ADDRESS`, `STACKCHAN_AUTOSTART`, `STACKCHAN_PYTHON`, and `STACKCHAN_WORKSPACE` environment variables.
- **Uninstall:** Remove `stackchan-status` in DSH Desktop’s plugin manager. Keep the shared configuration and dependencies if Codex still needs them.

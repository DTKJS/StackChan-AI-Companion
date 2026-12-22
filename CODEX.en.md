# Install the Codex plugin

[简体中文](CODEX.md) · **English**　|　[USB and Bluetooth](CONNECTION.en.md) · [Optional events and privacy](OPTIONAL-EVENTS.en.md)

`stackchan-codex` 0.3.0 · Windows x64 · Codex desktop app and CLI with local plugin and hook support. DSH is not required. The plugin reports activity, the bridge connects to the robot, and a Windows scheduled task can start the bridge on demand.

## 1. Prepare the installation folder

Keep the complete checkout or extracted package in a permanent location. Run the commands below in PowerShell from the folder containing `.agents/`, `plugins/`, `bridge/`, and `tools/`. Keep `.build/codex_approval.dll` and the plugin’s `.codex-plugin/` directory. Verify checksums and review the hook commands and startup scripts before installation.

## 2. Install bridge dependencies

These commands use the Python runtime bundled with Codex. The reference environment uses Python 3.12 x64, pyserial 3.5, and bleak 3.1.0. The initial installation downloads dependencies. If the bundled interpreter is missing, use the manual startup instructions below instead.

```powershell
$py = Join-Path $HOME '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
if (!(Test-Path -LiteralPath $py)) { throw 'Codex Python runtime not found' }
& $py -V
& $py -m pip install --target .build/python -r bridge/requirements.txt
```

Bluetooth-only and automatic modes also require the Bluetooth packages (Python 3.11 or later):

```powershell
& $py -m pip install --target .build/ble-python -r bridge/requirements-ble.txt
```

Resolve installation errors before continuing. Follow the [connection guide](CONNECTION.en.md) to set the serial port or Bluetooth address. If you also use DSH, run `$py` and `(Get-Location).Path` and use their outputs for `pythonPath` and `workspacePath`, respectively.

## 3. Install the plugin

If the CLI does not recognize these commands, check `codex plugin --help` for available subcommands. If you already have a marketplace with the same name, verify that it points to this directory and skip the first command.

```powershell
codex plugin marketplace add .
codex plugin add stackchan-codex@stackchan-local
codex plugin list --marketplace stackchan-local --json
```

Review the commands from `stackchan-codex@stackchan-local` in Codex Hooks settings or `/hooks` in the CLI. Trust only the commands you reviewed. Installing a plugin does not automatically authorize its hooks.

## 4. Choose one startup method

### Start with the desktop app

```powershell
.\tools\install-codex-launch.ps1
```

The script registers `StackChan-Codex-OnDemand` for the current user. It listens for Windows AppModel event 201 for `OpenAI.Codex_2p2nqsd0c76g0!App` and uses the bundled `pythonw.exe`. It does not run at boot or when only the CLI starts. Use manual startup if the runtime path or app ID differs on your system.

Quit and reopen Codex, then start a new local session. If DSH or Antigravity has already started the bridge, do not start a second instance manually. The bridge normally closes about three seconds after all three supported desktop apps have quit.

### Start manually

If you do not have the bundled runtime or prefer not to register a task, install Python 3.12 x64. The Windows hook falls back to `py.exe -3` when the bundled interpreter is unavailable, so check that this command works. Open a supported desktop app, then run the following in a separate terminal:

```powershell
py -3.12 -m pip install -r bridge/requirements.txt -r bridge/requirements-ble.txt
py -3.12 -B bridge/bridge.py --desktop
```

For CLI-only use, or if the desktop process is not recognized, replace the second command with `py -3.12 -B bridge/bridge.py --port COM7`. Substitute the actual serial port. This command uses USB only, ignores the desktop connection settings, and does not check activity titles or approval windows. Press Ctrl+C to stop it.

## 5. Verify and troubleshoot

Ask Codex to read a file, edit a test file, and run `node --test`. Typical states are `READING`, `CODING`, and `TESTING`. Short activities may finish before the next display refresh.

| Symptom | What to check |
|---|---|
| The display does not change | Check plugin activation and hook trust. Run `Get-NetTCPConnection -LocalPort 47653 -State Listen` to check for a local listener, then check the [device connection](CONNECTION.en.md). |
| You want to test events without a robot | With no other bridge running, execute `& $py -B bridge/bridge.py --preview` (replace `& $py` with `py -3.12` for a manual installation) and start a task from another terminal. Preview mode does not access the robot. Press Ctrl+C to stop. |
| `WAITING` does not appear | A permission request only triggers a check. The desktop bridge must also detect visible approval controls. A minimized window, unrecognized UI language, or missing DLL can prevent detection. The helper never clicks buttons or changes permissions. |
| Some detailed activities are missing | The default installation uses 11 hooks. Built-in web search and response streaming may need [optional event sources](OPTIONAL-EVENTS.en.md). Installation does not edit `config.toml` or enable telemetry. |

The approval helper source is in `tools/codex_approval.cpp`. To rebuild it, stop the bridge and run `.\tools\build-approval.ps1` with MinGW-w64 x64 `g++` available.

## 6. Move or uninstall

If you registered the on-demand task, run `.\tools\install-codex-launch.ps1 -Remove` in the original directory first. Uninstall the plugin with `codex plugin remove stackchan-codex@stackchan-local`. Check the DSH `workspacePath` and local marketplace path before moving files. Keep the shared settings and dependencies if DSH still uses them.

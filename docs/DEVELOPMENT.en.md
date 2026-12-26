# Checksums and offline tests

[简体中文](DEVELOPMENT.md) · **English**

## Verify SHA-256 checksums

Before editing any files, open PowerShell in the directory containing `SHA256SUMS.txt` from [GitHub Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) or an extracted release archive. The release manifest covers downloadable ZIP assets, while the manifest inside an archive covers its extracted contents. Use the matching manifest. Checksums detect changes; they are not digital signatures.

```powershell
Get-Content -LiteralPath SHA256SUMS.txt | ForEach-Object {
  $hash, $file = $_ -split '  ', 2
  if (!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hash) { throw "Mismatch: $file" }
}
```

If the command finishes without errors, all listed files match. If you downloaded only one asset, use `Get-FileHash -Algorithm SHA256` on that file and compare the result with the matching filename in the release manifest.

## Run tests from the repository

Run these commands from the repository root. The reference environment uses Python 3.12, Node.js, and MinGW-w64. Tests use simulated serial and Bluetooth devices and temporary loopback HTTP ports. They do not flash the robot.

```powershell
python -B -X utf8 -m unittest discover -s tests -p 'test_*.py'
node --test tests/dsh.test.mjs
foreach ($t in 'protocol_test','neon_state_test','ble_frame_test','status_hud_test') {
  g++ -std=c++17 "tests/$t.cpp" -o ".build/$t.exe"
  if ($LASTEXITCODE) { throw $t }
  & ".build/$t.exe"
  if ($LASTEXITCODE) { throw $t }
}
```

## Status protocol

`bridge/events.py` defines ten basic codes, `SC 0` through `SC 9`. The bridge encodes the source and activity label in the frame. For example, `running` with `TESTING` produces `SC 5 TESTING` for DSH, `SC 5 CODEX TESTING` for Codex, or `SC 5 AGY TESTING` for Antigravity, followed by one LF byte. `firmware/StackChanStatus/neon_state.h` maps matching state and label pairs to expressions. USB and Bluetooth use the same protocol.

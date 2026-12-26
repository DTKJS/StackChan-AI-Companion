# StackChan K151 firmware guide

[简体中文](README.md) · **English**　|　Neon BLE + HUD · 2026.12.25

**Check your hardware.** This firmware is for the M5Stack StackChan K151 (CoreS3, ESP32-S3, 16 MiB flash) with its matching base and servos. It is not a generic CoreS3 image. Skip flashing if you already have this firmware or are only updating a desktop plugin. If you are upgrading from `v2026.12.15` to enable Antigravity (`AGY` / `ANTIGRAVITY`) display support, use Method B (partial update) below.

> **Where to get prebuilt `.bin` images (`images/`):** To keep the Git source repository lightweight, prebuilt firmware binaries are distributed via [GitHub Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) (`stackchan-k151-neon-ble-hud-*.zip`, which includes `images/` and `SHA256SUMS.txt`) and **M5Burner** (`StackChan-AI-Companion`).

![Preview of all 24 Neon expressions](preview/firmware-preview.png)

This build supports USB serial and Bluetooth Low Energy (BLE). Animations target 30 FPS, with a blink of about 240 ms between most expressions. The status bar shows the active connection and a smoothed five-segment battery gauge. The robot handles touch input, head movements, lights, and sounds. When it detects an AXP2101 power management chip, the firmware limits the charging voltage to 4.0 V, so the battery gauge may not reach 100%.

## 1. Choose a flashing method

| Method | When to use it | Effect on existing data |
|---|---|---|
| A · Full flash | First installation or migration to this project’s partition layout | **Overwrites firmware, settings, animations, and Bluetooth bonds.** Pair again afterward. |
| B · Partial update | The installed partition table matches `images/partitions.bin` and you have confirmed the device boots from `ota_0` | Writes only the application and additional animation frames. Preserves the partition table and pairing data in NVS. |

**Choose one method, never both.** Stop if you are unsure of your hardware or security settings. These instructions are not for devices with secure boot or flash encryption enabled. Do not use Arduino’s default `merged.bin` or the default application offset `0x10000`. This project uses `0x20000` for the application.

The application and additional frames have run on a K151. **The assembled 16 MiB image has passed offline checks but has not been flashed to a device as a single image.** It contains the bootloader, partition table, OTA boot record, application, and additional frames. It contains neither personal device data nor the old GBZ1 atlas. It is not a factory recovery image.

## 2. Check the device and back it up

Open PowerShell in the folder containing `images/`. Verify `SHA256SUMS.txt` first. Quit DSH, Codex, Antigravity, serial monitors, and other programs using the serial port. Use a USB data cable, maintain stable power, and leave space for head movement. Bluetooth carries status updates only; it cannot flash the firmware.

These examples use esptool 5.1.0. Replace `COM7` with your actual port.

```powershell
python -m pip install esptool==5.1.0
$port = 'COM7'
python -m esptool --chip esp32s3 --port $port flash-id
```

**Check that the output identifies an ESP32-S3 with 16 MiB of flash before proceeding.** Run the backup in the same PowerShell window:

```powershell
$backup = Join-Path $HOME ("K151-private-" + (Get-Date -Format yyyyMMdd-HHmmss) + '.bin')
if (Test-Path -LiteralPath $backup) { throw 'Backup file already exists' }
python -m esptool --chip esp32s3 --port $port read-flash 0 0x1000000 $backup
if ($LASTEXITCODE -ne 0 -or (Get-Item -LiteralPath $backup).Length -ne 16777216) { throw 'Backup failed' }
Get-FileHash -LiteralPath $backup -Algorithm SHA256
```

Store the backup and hash safely. Confirm that you have a recovery plan before writing to flash. File size and a checksum alone do not prove that a backup is restorable. Do not upload the device backup.

## 3. Write the firmware

### A · Full flash (overwrites all data)

Proceed only after confirming hardware compatibility and making a backup. Skip this section if you chose a partial update.

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 write-flash 0x0 images/StackChan-K151-Neon-full.bin
```

### B · Partial update (preserves pairing)

Use this method only if you have confirmed that the device boots from `ota_0`. The following check compares the partition table in your new backup with the release table. **It does not identify the active boot partition.** Do not run the write command if the comparison fails or you cannot confirm the boot partition.

```powershell
$b = [IO.File]::ReadAllBytes($backup)
$t = [IO.File]::ReadAllBytes((Resolve-Path images/partitions.bin).Path)
if ([Convert]::ToBase64String($b,0x8000,$t.Length) -cne [Convert]::ToBase64String($t)) { throw 'Partition mismatch' }
```

After confirming that the layouts match, write the application and its additional frames:

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 write-flash 0x20000 images/StackChanStatus.ino.bin 0x9F0000 images/neon-midpoints.bin
```

## 4. Verify the result

- Wait for successful write verification and reboot. Check for Neon eyes on the display. If verification fails, stop and check power, the serial connection, and the backup. Restore only a verified backup from this device.
- Tap the screen to view `USB LIVE` or `BLE LIVE` once connected. For Bluetooth, add `StackChan Status` in Windows, enter the `PAIR PIN` shown on the screen, and use the `BT:` address in your desktop configuration.
- To check boot logs, stop the bridge first to release the serial port. Look for `BOOT BLE ready=1` and `BOOT Neon target=30 fps`. If the animation falls back to 15 FPS, verify the additional frames at `0x9F0000` and their CRC32, `178DD711`.

## 5. For developers: compiling and rebuilding the image

`StackChanStatus/` contains the sketch, driver headers, sounds, generated `neon_data.h`, and `partitions.csv`. You do not need to regenerate the GIFs. The reference environment uses Arduino CLI, Arduino-ESP32 3.3.6, M5GFX 0.3.0, M5Unified 0.3.0, M5StackChan 1.1.1, NimBLE-Arduino 2.6.0, and their dependencies. Install these components in your Arduino environment.

This command compiles the sketch without connecting to a device:

```powershell
arduino-cli compile --fqbn 'esp32:esp32:m5stack_cores3:USBMode=hwcdc,CDCOnBoot=cdc,EraseFlash=none' `
  --build-property 'build.partitions=stackchan_k151' --build-property 'upload.maximum_size=5177344' `
  --build-property 'compiler.cpp.extra_flags=-DSTACKCHAN_NEON -DSTACKCHAN_BLE' `
  --output-dir build StackChanStatus
```

The following commands rebuild the full image from the **released components** in `images/`, not the newly compiled files in `build/`. Use a new output filename and check that the two SHA-256 values match.

```powershell
python build_image.py images rebuilt.bin
Get-FileHash rebuilt.bin,images/StackChan-K151-Neon-full.bin
```

To substitute a locally compiled application, work on a separate copy of the components. Verify the chip, partition table, maximum application size of `0x4F0000`, and matching animation data. See the [third-party notices](licenses/README.en.md).

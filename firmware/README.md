# StackChan K151 固件指南

**简体中文** · [English](README.en.md)　|　Neon BLE + HUD · 2026.12.25

**请核对硬件。** 本固件仅适用于 M5Stack StackChan K151（CoreS3、ESP32-S3、16 MiB Flash），需要匹配的底座和舵机。它不是通用 CoreS3 固件。若已使用本版固件，或仅更新电脑端插件，无需重新刷写；若从 `v2026.12.15` 升级以支持 Antigravity（`AGY` / `ANTIGRAVITY` 显示），请使用下方方式 B 局部升级。

> **获取预编译固件镜像（`images/`）：** 为保持源码仓库精简，预编译 `.bin` 镜像不存放在 Git 源码目录中。请直接从 [GitHub Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) 下载 `stackchan-k151-neon-ble-hud-*.zip`（解压后即包含 `images/` 与 `SHA256SUMS.txt`），或在 **M5Burner** 中搜索 `StackChan-AI-Companion` 直接烧录。

![Neon 系列 24 种表情预览](preview/firmware-preview.png)

本版支持 USB 串口和低功耗蓝牙（BLE）。动画目标帧率为 30 FPS，常规切换使用约 240 毫秒的眨眼过渡。状态栏显示连接方式和经过平滑处理的五格电量。触摸、头部动作、灯光和提示音均由设备控制。检测到 AXP2101 电源管理芯片时，固件会将充电电压上限设为 4.0 V，电量读数可能不会达到 100%。

## 1. 选择刷写方式

| 方式 | 适用情况 | 对已有数据的影响 |
|---|---|---|
| A · 整片写入 | 首次安装本固件，或需切换到本项目的分区布局 | **覆盖原固件、配置、动画和蓝牙配对信息。** 之后需要重新配对。 |
| B · 局部升级 | 当前分区表与 `images/partitions.bin` 一致，且确认从 `ota_0` 启动 | 仅写入主程序和动画补充帧，保留分区表和 NVS 中的配对信息。 |

**两种方式只选一种。** 硬件型号或安全设置不明时请停止操作。不适用于已启用安全启动或 Flash 加密的设备。请勿使用 Arduino 默认的 `merged.bin` 或默认应用地址 `0x10000`。本项目的应用地址为 `0x20000`。

主程序和补充帧已在 K151 上运行。**本次组装的 16 MiB 整片镜像已通过离线校验，尚未单独进行整片刷写测试。** 镜像由引导程序、分区表、OTA 启动记录、主程序和补充帧组装而成，不含个人设备数据或旧版 GBZ1 图集，也不是出厂恢复镜像。

## 2. 核对设备并备份

在含 `images/` 的目录中打开 PowerShell。请先根据 `SHA256SUMS.txt` 核对文件，然后关闭 DSH、Codex、Antigravity、串口监视器及其他占用串口的程序。使用 USB 数据线，确保供电稳定，并为头部动作留出空间。蓝牙仅用于传输状态，不用于刷写固件。

下列示例使用 esptool 5.1.0。请将 `COM7` 改为实际串口号。

```powershell
python -m pip install esptool==5.1.0
$port = 'COM7'
python -m esptool --chip esp32s3 --port $port flash-id
```

**请确认输出中的芯片为 ESP32-S3、Flash 容量为 16 MiB，再继续备份。** 在同一 PowerShell 窗口中运行：

```powershell
$backup = Join-Path $HOME ("K151-private-" + (Get-Date -Format yyyyMMdd-HHmmss) + '.bin')
if (Test-Path -LiteralPath $backup) { throw 'Backup file already exists' }
python -m esptool --chip esp32s3 --port $port read-flash 0 0x1000000 $backup
if ($LASTEXITCODE -ne 0 -or (Get-Item -LiteralPath $backup).Length -ne 16777216) { throw 'Backup failed' }
Get-FileHash -LiteralPath $backup -Algorithm SHA256
```

请妥善保存备份和校验值，确认备份可用于恢复后再写入。文件大小和哈希只能帮助核对文件，不能证明备份一定可恢复。请勿上传原机备份。

## 3. 写入固件

### A · 整片写入（覆盖全部数据）

仅在已确认硬件兼容且已备份时执行。若选择局部升级，请跳过本节。

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 write-flash 0x0 images/StackChan-K151-Neon-full.bin
```

### B · 局部升级（保留配对信息）

仅在已确认从 `ota_0` 启动时使用。以下命令从本次备份中读取分区表进行比较，**不能判断当前启动分区**。若比较失败或无法确认启动分区，请勿执行写入命令。

```powershell
$b = [IO.File]::ReadAllBytes($backup)
$t = [IO.File]::ReadAllBytes((Resolve-Path images/partitions.bin).Path)
if ([Convert]::ToBase64String($b,0x8000,$t.Length) -cne [Convert]::ToBase64String($t)) { throw 'Partition mismatch' }
```

确认分区一致后，写入主程序和配套的动画补充帧：

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 write-flash 0x20000 images/StackChanStatus.ino.bin 0x9F0000 images/neon-midpoints.bin
```

## 4. 验证结果

- 待工具报告写入校验成功并重启后，确认屏幕出现 Neon 表情。失败时请停止写入，检查供电、串口和备份。恢复时只使用这台设备自身的已验证备份。
- 轻触屏幕打开状态页。连接成功时显示 `USB LIVE` 或 `BLE LIVE`。使用蓝牙时，在 Windows 添加 `StackChan Status`，按屏幕上的 `PAIR PIN` 完成配对，并将 `BT:` 地址填入电脑端配置。
- 如需读取启动日志，请先关闭桥接以释放串口。预期显示 `BOOT BLE ready=1` 和 `BOOT Neon target=30 fps`。若回落到 15 FPS，请核对补充帧的地址 `0x9F0000` 及 CRC32 `178DD711`。

## 5. 开发者：编译与镜像重建

`StackChanStatus/` 包含草图、驱动头文件、音效、预生成的 `neon_data.h` 和 `partitions.csv`。无需重新生成 GIF。参考环境：Arduino CLI、Arduino-ESP32 3.3.6、M5GFX 0.3.0、M5Unified 0.3.0、M5StackChan 1.1.1、NimBLE-Arduino 2.6.0 及所需依赖。请在 Arduino 环境中安装这些组件。

以下命令只编译，不连接设备：

```powershell
arduino-cli compile --fqbn 'esp32:esp32:m5stack_cores3:USBMode=hwcdc,CDCOnBoot=cdc,EraseFlash=none' `
  --build-property 'build.partitions=stackchan_k151' --build-property 'upload.maximum_size=5177344' `
  --build-property 'compiler.cpp.extra_flags=-DSTACKCHAN_NEON -DSTACKCHAN_BLE' `
  --output-dir build StackChanStatus
```

以下命令从 `images/` 中的**发布组件**重建整片镜像，不会使用刚编译的 `build/` 内容。请指定尚不存在的输出文件，核对两个 SHA-256 值是否一致。

```powershell
python build_image.py images rebuilt.bin
Get-FileHash rebuilt.bin,images/StackChan-K151-Neon-full.bin
```

若需换用自行编译的主程序，请另建组件副本并核对芯片、分区表、应用大小上限 `0x4F0000` 和配套动画数据。参阅[第三方组件声明](licenses/README.md)。

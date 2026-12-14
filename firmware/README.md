# StackChan Neon · K151 固件 | 2026.12.15

**仅适用于本项目的 M5Stack StackChan K151（CoreS3 / ESP32-S3、16 MiB Flash、匹配的底座及舵机）。** 不是通用 CoreS3 固件。已有同版的机器人无需重刷。Windows 上的插件、串口与蓝牙配置在电脑端完成。

![24 种状态的设计预览](preview/firmware-preview.png)

24 种表情，目标 30 FPS，常规状态间眨眼过渡约 240 ms；紧急提示可打断过渡。支持 USB 串口和已配对的 BLE，状态栏包含电量滤波、五格电量和连接图标。固件保留头部动作、灯光、声音和触摸状态页。识别到 AXP2101 时设置 4.0 V 充电上限，电量不一定显示为 100%。

## 选一种写入方式，不要两种都执行

- **新装或切换分区布局**：用 `images/StackChan-K151-Neon-full.bin`，起始地址 `0x000000`，长度 16,777,216 字节。**整片覆盖**，包括旧固件、配置、原动画与蓝牙绑定。不是出厂镜像。刷后需要重新配对。
- **升级已有同分区的 K151**：确认设备分区表与本包 `partitions.bin` 一致，且正在从 `ota_0` 启动。写应用 `0x020000` 和补充帧 `0x9F0000`，不改 NVS 或分区表。若已经使用本包同一份补充帧，可只写应用。不要对未知布局做局部更新。
- **只有 USB 插件需要升级，或不确定硬件型号时**：不要写入。禁止用 Arduino 默认 `merged.bin` 或默认的 `0x10000` 应用地址。本版 `ota_0` 从 `0x20000` 开始。

### 写入前

先校验随包 `SHA256SUMS.txt`。备份原固件和配置，确认备份可恢复、供电稳定、舵机有活动空间。关闭两个桌面应用、串口监视器和其他占用串口的工具，用 USB 数据线连接。确认芯片、Flash 容量、串口及设备安全设置；不适用于启用了安全启动或 Flash 加密的设备。以下命令按本项目用过的 esptool 5.1.0 编写，需在含 `images/` 的目录中运行。请将 `COM7` 改为本机实际端口。不要上传备份。

```powershell
python -m pip install esptool==5.1.0
$port = 'COM7'
python -m esptool --chip esp32s3 --port $port flash-id
# 先确认 16 MiB，备份到新的私有路径，不要覆盖旧备份
$backup = Join-Path $HOME ("K151-private-" + (Get-Date -Format yyyyMMdd-HHmmss) + '.bin')
python -m esptool --chip esp32s3 --port $port read-flash 0 0x1000000 $backup
if ($LASTEXITCODE -ne 0 -or (Get-Item $backup).Length -ne 16777216) { throw 'Backup failed' }
Get-FileHash $backup -Algorithm SHA256
```

**A · 首次安装，覆盖全部数据**（确认备份后再执行）：

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 write-flash 0x0 images/StackChan-K151-Neon-full.bin
```

**B · 同布局局部升级，保留配对**（不要与 A 连用）：

```powershell
# 对比备份内的分区表；还需确认当前设备从 ota_0 启动
$b = [IO.File]::ReadAllBytes($backup)
$t = [IO.File]::ReadAllBytes((Resolve-Path images/partitions.bin).Path)
if ([Convert]::ToBase64String($b,0x8000,$t.Length) -cne [Convert]::ToBase64String($t)) { throw 'Partition mismatch' }
python -m esptool --chip esp32s3 --port $port --baud 460800 write-flash 0x20000 images/StackChanStatus.ino.bin 0x9F0000 images/neon-midpoints.bin
```

等待写入校验成功后重启。失败时停止操作，确认端口、供电和备份；恢复只能使用这台设备自身的已验证备份。不要从 BLE 刷写。

## 验收与来源

1. 屏幕应显示 Neon 眼睛。未连接主机时可离线或休眠；轻触状态页查看 `BT:` 地址。Windows 添加 `StackChan Status`，按屏幕上的 `PAIR PIN` 完成配对。切勿公开地址或配对码。
2. 启用电脑端桥接后，做一次读文件和运行测试。使用 `auto` 时拔掉 USB 应切换到 BLE，插回后 USB 优先。要单独查启动日志时，先关闭桥接释放串口。预期 `BOOT BLE ready=1`、`BOOT Neon target=30 fps`。若回落到 15 FPS，检查补充帧偏移与校验值。
3. 本包应用来自已在 K151 上运行的 BLE + HUD 构建；补充帧为同一套已验证的 Neon 30 FPS 资源，CRC32 `178DD711`。**整片镜像是重新组装并离线校验的发布产物，未单独进行整片实机刷写测试。** 它从空白字节生成，含 bootloader、分区表、OTA 选择记录、应用、补充帧；无设备转储、NVS 数据或旧版 GBZ1 图集。Neon 构建不加载旧图集。

## 开发者：重建

`StackChanStatus/` 含原始草图、驱动头文件、声音、预生成 `neon_data.h` 与 `partitions.csv`。不用重新生成 GIF。参考环境：Arduino CLI，Arduino-ESP32 3.3.6，M5GFX 0.3.0、M5Unified 0.3.0、M5StackChan 1.1.1、NimBLE-Arduino 2.6.0 及所需依赖。需将这些库装入本机 Arduino 环境。以下步骤不写设备：

```powershell
arduino-cli compile --fqbn 'esp32:esp32:m5stack_cores3:USBMode=hwcdc,CDCOnBoot=cdc,EraseFlash=none' `
  --build-property 'build.partitions=stackchan_k151' --build-property 'upload.maximum_size=5177344' `
  --build-property 'compiler.cpp.extra_flags=-DSTACKCHAN_NEON -DSTACKCHAN_BLE' `
  --output-dir build StackChanStatus
# 仅用随包已验证的组件重新生成整片文件，输出路径必须不存在
python build_image.py images rebuilt.bin
Get-FileHash rebuilt.bin,images/StackChan-K151-Neon-full.bin
```

`build_image.py` 默认读取指定目录中的发布组件，不会自动拿 `build/` 中的编译结果。要替换本地应用，另建工作副本，检查分区表、芯片、应用尺寸上限 `0x4F0000` 和资源匹配后再组装。各开发库的许可与声明见 `licenses/`。本包不为原工程代选开源许可证。

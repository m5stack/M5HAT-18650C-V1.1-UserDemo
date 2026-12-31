# CellScope V1.0.0 · StickS3 + HAT 18650C V1.1

[Firmware BIN](Hat-18650C-V1.1_StickS3_CellScope_M5UserDemo_V1.0.bin) · [SHA256SUMS](SHA256SUMS) · [English](../README.md) · [简体中文](../README.zh-CN.md)

## English

The V1.0 package contains CellScope `V1.0.0` for StickS3 (K150) and HAT 18650C V1.1 (U080-V11). The single BIN includes the bootloader, partition table and application.

**Flashing this image clears saved settings and calibration.** For upgrades that preserve these settings, follow the [source build instructions](../README.md#build-and-flash).

1. Download the BIN and `SHA256SUMS` into the same folder. Run the check below and confirm the result is `True` or `OK`.
2. Connect the StickS3 USB-C port to your computer with a data cable and close the serial monitor.
3. Select **ESP32-S3, DIO, 80 MHz, 8 MB** in the flash tool and write the BIN at **0x0000**. After restart, press B to choose the language and A to continue.

## 简体中文

V1.0 发布包内的 CellScope 固件版本为 `V1.0.0`，适用于 StickS3（K150）和 HAT 18650C V1.1（U080-V11）。全量 BIN 包含引导程序、分区表和应用固件。

**全量烧录会清除已保存的设置和校准参数。** 升级时如需保留这些数据，请按[源码编译与烧录说明](../README.zh-CN.md#编译与烧录)操作。

1. 将 BIN 和 `SHA256SUMS` 下载到同一目录，运行下方校验命令，确认输出为 `True` 或 `OK`。
2. 用数据线将 StickS3 的 USB-C 口连接到电脑，关闭串口监视器。
3. 烧录工具选择 **ESP32-S3、DIO、80 MHz、8 MB**，将 BIN 写入 **0x0000**。重启后短按 B 切换语言，短按 A 继续。

## SHA-256

Windows PowerShell

~~~powershell
$bin = 'Hat-18650C-V1.1_StickS3_CellScope_M5UserDemo_V1.0.bin'
$expected = ((Get-Content -LiteralPath SHA256SUMS -TotalCount 1) -split ' ')[0]
(Get-FileHash -Algorithm SHA256 -LiteralPath $bin).Hash -eq $expected
~~~

Linux

~~~sh
sha256sum -c SHA256SUMS
~~~

macOS

~~~sh
shasum -a 256 -c SHA256SUMS
~~~

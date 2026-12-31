# LeoOS v0.4.0 烧录指南

适用正点原子 ATK-DNESP32S3 V1.4，16 MiB Flash、8 MiB 八线 PSRAM 和 320×240 ST7789 屏。仅供乐鑫芯片使用。已开启安全启动或 Flash 加密的设备请使用自己的签名与加密流程。

从 [GitHub Release](https://github.com/realLeoKnox/LeoOS/releases/tag/v0.4.0) 下载固件、SHA256SUMS.txt 和 THIRD-PARTY-NOTICES.txt。用 macOS 的 `shasum -a 256 文件名` 或 PowerShell 的 `Get-FileHash 文件名` 对照对应的 SHA-256。分区包请先解压，再从解压目录执行命令。

先备份重要数据。使用数据线连接 UART，关闭串口监视器。以下使用 esptool 4.x，把 COM5 换成实际串口，如 /dev/ttyUSB0 或 /dev/cu.usbserial-xxxx。

```sh
python3 -m pip install "esptool>=4.8,<5"
```

## 新板或允许重置设置

**完整镜像覆盖 NVS，会清除已保存的 Wi-Fi、天气位置和设备设置。** 图形工具选 ESP32-S3，DIO、80 MHz、16 MB，将 full.bin 文件写入 0x0。也可执行

```sh
python3 -m esptool --chip esp32s3 --port COM5 --baud 460800 write_flash 0x0 LeoOS-v0.4.0-ESP32S3-16MB-full.bin
```

## 相同分区布局的设备升级

仅在确认原分区表与本版一致时使用 parts.zip。NVS 位于 0x9000，长度 0x6000。不要全片擦除。以下四段写入避开 NVS 和 PHY 区域，仍会替换应用内编译的自定义课表地址。需要私人课表时请先按仓库 README 配置并自行构建。

```sh
python3 -m esptool --chip esp32s3 --port COM5 --baud 460800 write_flash --flash_mode dio --flash_freq 80m --flash_size 16MB 0x0 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin 0x10000 esp32_timetable.bin 0x410000 srmodels/srmodels.bin
```

## 首次启动

1. 下载连接超时时，按住 BOOT，点按 RESET，再松开 BOOT 并重试。烧录后松开 BOOT，点按 RESET。
2. 如需配网，连接屏幕所示热点，访问 <http://192.168.4.1> 配置 2.4 GHz Wi-Fi。
3. 在同一可信网络扫码打开控制台。运行时长按 BOOT 查看本次开机的控制码。重启后重新获取。
4. 验证桌面、天气定位、SD 状态和应用切换。公开版没有预设课表服务，课表显示未配置属正常现象。烧录无需格式化 SD 卡。

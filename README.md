# LeoOS

[下载 v0.4.0 固件](https://github.com/realLeoKnox/LeoOS/releases/tag/v0.4.0) · [烧录与保留配置升级](docs/FLASHING.md)

**已有设备请先看升级说明。** 完整镜像会清除设备保存的 Wi-Fi 和天气位置。

一块 ESP32-S3、一块 2.4 英寸屏幕，就能在桌上看下一节课、查未来六小时的降水概率，或直接说“打开天气”。LeoOS 把九个应用编译在同一份固件里。日常操作可以用板载按键、离线语音或手机浏览器完成。

![LeoOS 第一页、第二页与逐小时天气](docs/images/launcher.png)

*使用固件绘制代码和示例数据生成的横屏预览。设备也支持竖屏与倒置。*

**硬件** ATK-DNESP32S3 V1.4 · ATK-MD0240 ST7789 · 320 × 240 · 16 MiB Flash · 8 MiB PSRAM
**开发环境** ESP-IDF 5.2.5 · FreeRTOS · LVGL 8.3.10 · ESP-SR

[烧录与首次使用](#快速开始) · [手机伴侣](docs/COMPANION.md) · [语音口令](docs/XIAOZHI.md) · [天气](docs/WEATHER-HOURLY.md) · [完整手册](docs/GUIDE.md)

## 能做什么

| 应用 | 主要功能 |
| --- | --- |
| 课程表 | 查看下一节课、单日和整周课表，按教学周显示调课后的教室 |
| 天气预报 | 首页看当前气温与未来六小时趋势，切换日期查看五天预报、湿度和降水概率 |
| 语音助手 | 39 条中文本地口令，按需进入小智云端对话。可通过 MCP 查课、读天气和控制设备 |
| 网络监控 | 查看本机 Wi-Fi 信号、信道、局域网地址和信号变化 |
| 文件浏览 | 浏览 microSD 卡上的 LeoOS 目录，查看文件大小和剩余空间 |
| 环境监测 | 查看光照、接近感应和光线变化 |
| 姿态监测 | 查看三轴加速度与屏幕朝向，切换自动或手动旋转 |
| 系统信息 | 查看运行状态、内存和存储信息 |
| 系统设置 | 管理亮度、自动调光和已保存的 Wi-Fi 网络 |

## 快速开始

### 1. 接好屏幕

断电后把 ATK-MD0240 插在 WIRELESS 接口，**用 P5 跳线帽连接 IO_SET 与 LCD_DC**。通过 USB 数据线连接开发板。microSD 可选，GPIO2 用作 SD 片选。挂载失败时固件会继续启动，不会格式化卡。

### 2. 准备工程

使用已加载 [ESP-IDF 5.2.5](https://github.com/espressif/esp-idf/releases/tag/v5.2.5) 的终端，准备好 Git、Python 3 和 curl。以下命令适用于 macOS 和 Linux。

```sh
git clone https://github.com/realLeoKnox/LeoOS.git
cd LeoOS
export IDF_COMPONENT_MANAGER=0
python3 tools/get_voice.py
idf.py -B voicebuild set-target esp32s3
idf.py -B voicebuild menuconfig
```

依赖脚本会下载并适配固定版本的语音、音频和 DSP 组件。已有工程升级时保留原来的 `sdkconfig`，跳过 `set-target`。

**要启用课表同步**，在 `Timetable display → Timetable API URL` 中设置自己的 HTTPS 接口。仓库默认值为 `https://example.invalid/api/timetable`。未配置时课表显示未配置，跳过同步，其他应用仍可使用。仓库不包含个人课表或后端服务。

[示例 JSON](examples/timetable.json) · [课表字段说明](docs/GUIDE.md#课表接口)

### 3. 编译与烧录

```sh
idf.py -B voicebuild build
# 将 /dev/ttyUSB0 替换为实际串口，例如 macOS 的 /dev/cu.usbserial-xxxx
idf.py -B voicebuild -p /dev/ttyUSB0 flash monitor
```

首次使用完整的 `flash`，以便同时写入 [分区表](partitions.csv)、应用和语音模型。只有在板上分区表和模型与本次构建一致时，才可用 `app-flash` 单独升级应用。按 Ctrl+] 退出串口监视器。

### 4. 第一次开机

1. **配网**　连接屏幕显示的 `Timetable-xxxx` 热点，使用屏幕上的密码，在浏览器打开 <http://192.168.4.1>。选择 2.4 GHz Wi-Fi。也可使用 [BLE 配网](docs/GUIDE.md#蓝牙配网)。
2. **连接手机**　手机切回相同的 Wi-Fi，扫描开机二维码。运行时长按 BOOT 可重新显示地址和 8 位控制码。二维码只包含局域网地址。
3. **设置天气**　进入手机控制台的天气栏，搜索城市或区县、核对上级地区，点“保存到设备”。此后开发板每 30 分钟独立更新。普通 HTTP 页面可能无法使用手机定位，也可手动输入纬度和经度。
4. **试试语音**　说“你好小智”，听完提示音后说“打开天气”。本地指令无需联网。想问“明天要带伞吗”，先唤醒并说“开始聊天”，再按提示绑定或提问。

## 常用按键

| 按键 | 桌面 | 天气详情 |
| --- | --- | --- |
| KEY0 / KEY1 | 上一个 / 下一个应用 | 前一天 / 后一天 |
| KEY2 | 打开应用 | 短按切时段，长按切换五日总览 |
| KEY3 | 快速进入课表 | 返回桌面 |
| BOOT | 短按监听本地口令，长按显示手机连接信息 | 同左 |

长按 KEY3 控制亮灭屏。请勿在上电时按住 BOOT。

## 数据与连接

- **局域网**　手机控制页由开发板提供。HTTP 使用明文，建议只在可信网络下使用，避免直接映射到公网。BLE 当前用于配网。
- **语音**　唤醒词和固定口令在本地处理。进入云端对话后，小智可接收语音及所调用工具返回的课程或天气信息。
- **天气**　位置经确认后写入 NVS。设备向 [Open-Meteo](https://open-meteo.com/) 请求天气，坐标保留两位小数。可在手机端清除位置。
- **构建产物**　自定义课表地址会编入固件。设备每次开机首次联网时随机生成 8 位控制码，断网重连保持不变，重启后长按 BOOT 查看新码。不要上传私人固件、`sdkconfig`、设备日志或真实课表响应。

## 开发文档

| 文档 | 内容 |
| --- | --- |
| [使用手册](docs/GUIDE.md) | 硬件引脚、课表协议、配网、按键与故障排查 |
| [启动器设计](docs/DESIGN.md) | 双布局、传感器、帧缓冲与非阻塞转场 |
| [LeoOS Companion](docs/COMPANION.md) | HTTP 接口、手机定位、认证与 BLE 边界 |
| [语音与 MCP](docs/XIAOZHI.md) | 本地词表、云端会话、设备工具 |
| [天气应用](docs/FORECAST.md) · [逐小时预报与地名搜索](docs/WEATHER-HOURLY.md) | 温度趋势、降水概率、地名库维护 |
| [测试说明](docs/TESTING.md) | 主机回归、浏览器测试与实机验收 |

LeoOS 源自 [timetable-xiaozhi](https://github.com/realLeoKnox/timetable-xiaozhi)，保留了原项目的初始提交和构建产物名 `esp32_timetable.bin`。当前固件从板载 Flash 启动，microSD 用于文件与日志。

第三方组件与数据的来源及许可见 [致谢与依赖](docs/THIRD-PARTY.md)。

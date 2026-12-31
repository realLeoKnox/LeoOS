# LeoOS Companion 使用与验收

## 连接

1. 手机与开发板连接同一可信 Wi-Fi，确保路由器允许局域网设备互访。首次配网仍按原来的热点或 BLE 流程操作。
2. 启动后首次局域网服务就绪时，若仍在桌面且没有进入其他操作，设备显示二维码 30 秒。扫码打开网页，或者直接输入屏幕上的地址。二维码内容仅有局域网 HTTP 地址，不含控制码。KEY3 可提前返回。
3. 在运行时长按 BOOT 约 0.7 秒可重新显示二维码和 8 位控制码，20 秒后隐藏。勿按住 BOOT 上电。在手机输入控制码，点“连接设备”。网页刷新或断开后需重新输入。
4. 在“设备存储”查看 SD 挂载状态、可用和总容量。应用按钮、亮度、自动调光、亮灭屏和课程表导航均复用现有事件队列。自动调光需要光线传感器正常工作。

设备仅接受同子网连接并校验 Host。控制请求要求 X-Control-Pin，连续失败 5 次暂停 30 秒。设备每次开机首次联网时随机生成 8 位控制码，断网重连保持不变，重启后长按 BOOT 查看新码。界面在内存中持有控制码，断开后清除。HTTP 无链路加密，请勿在公共网络使用或直接暴露公网。二维码图片中没有口令，长按后屏幕下方数字仍需保密。

## 桌面天气

支持县级市、区县、简称和拼音。地名优先在手机本地匹配，未匹配时才自动使用在线搜索。详见 [逐小时天气和县级搜索](WEATHER-HOURLY.md)。

1. 在手机控制台的天气栏定位、输入“纬度,经度”或搜索并选中城市，确认地点后点 **保存到设备**。此后可关闭网页。移动到其他城市后需要手动更新位置。
2. 开发板联网、校时、完成首次课表请求后（未配置则跳过请求）自动请求 Open-Meteo。成功后每 30 分钟更新，失败后 5 分钟重试。顶部显示天气符号和摄氏温度。竖屏保留 Wi-Fi 图标。灰色横线表示尚未获取读数，琥珀色表示失败或数据超过一小时。没有位置时沿用原桌面。
3. 控制台可查看最近更新距今几分钟。点 **清除位置** 确认后，设备删除保存的坐标，停止后续更新。位置只存两位小数的经纬度，在 NVS 中保留到主动清除。天气结果仅在内存缓存，重启后重新获取。断网时不能获取新数据。
4. 鉴权接口 POST /api/weather 接收纯文本纬度及经度的百分之一度整数，用逗号隔开，或 clear。使用原有 X-Control-Pin 请求头。GET /api/status 中的 weather 对象只返回配置状态、刷新状态、温度、天气代码及数据年龄（秒），不返回坐标。局域网 HTTP 不加密，请仅在可信网络上操作。设备通过验证证书的 HTTPS 发送坐标至 Open-Meteo。

### 手机定位选择

- 先点“手机定位”。若浏览器支持安全上下文并授权，将优先用系统提供的位置，精度取决于手机。坐标四舍五入到两位小数再查询。
- 普通局域网 HTTP 页面常被浏览器禁止定位。展开说明下载定位页，在允许本地文件定位的浏览器中单独打开，或者将 main/location.html 放在自有 HTTPS 站点。点定位，复制结果，回控制台粘贴“纬度,经度”并点查询。该页无需控制码，不读取设备地址，不向外部服务传送坐标。部分手机系统的文件预览不执行脚本。
- 可直接输入城市名或拼音查询后点选。拒绝定位或超时不会自动访问 IP 定位商，只有点“IP 估算”才请求 ipapi.co。VPN 和运营商出口可能造成偏差。
- 手机预览和城市搜索需联网，数据由 Open-Meteo 提供。只有点击保存才写入开发板，不写 SD 卡。网络受限时局域网设备控制仍可用。控制页不加载第三方脚本。第三方天气请求不附带设备控制码。

## 构建和烧录

本版实测 ESP-IDF 5.2.5，ESP32-S3，16 MiB Flash、8 MiB PSRAM。构建前加载 ESP-IDF 环境。全新解压后运行以下命令，menuconfig 中设置自己的 Timetable API URL，板型、模型、PSRAM 配置见 ../README.md 与 XIAOZHI.md。将串口替换为实际设备端口。

```sh
cd LeoOS
export IDF_COMPONENT_MANAGER=0
python3 tools/get_voice.py
idf.py -B voicebuild set-target esp32s3
idf.py -B voicebuild menuconfig
idf.py -B voicebuild build
idf.py -B voicebuild -p /dev/cu.usbserial-140 flash monitor
```

已有本项目离线语音版且分区、模型与当前构建一致时，保留 sdkconfig 和构建目录，可只运行以下命令。无需擦除 Flash 或格式化 SD 卡。退出串口监视器使用 Ctrl+]。

```sh
export IDF_COMPONENT_MANAGER=0
idf.py -B voicebuild build
idf.py -B voicebuild -p /dev/cu.usbserial-140 app-flash monitor
```

## 验收

- 串口检查 Companion QR ready、local ready 和课程表 parsed。手机实扫横竖屏，不输入 PIN 无法读状态。长按 BOOT 输入正确码后检查桌面、网络监控、系统设置、周课表、返回桌面。调亮一次再恢复自动调光。
- 将控制台 SD 两个容量与设备系统信息核对。只查看状态，不热拔卡。断开控制台后验证回到登录页。
- 测试手机权限允许、拒绝、定位超时、手动选择同名城市、IP 备用。Chrome 安装且 Node 可解析 playwright 时可运行 node tests/companion.cjs，模拟三种定位结果，不需要板子。
- 设备控制端采用 main/control.c 既有 HTTP 服务。QR 使用 LVGL 所带 qrcodegen，固定版本 2，缓存 80 字节模块数据并保留四模块静区。开发板天气复用课表下载任务，不新增任务栈。可运行 python3 tests/test_weather.py 验证模拟计时、失败重试与位置更换。

## BLE 扩展边界

当前 sdkconfig 启用 NimBLE。main/ble_setup.c 使用 ESP-IDF Wi-Fi provisioning 与 protocomm Security 1、配网 PoP，现有 BLE 服务仅负责配网。此版未增加常驻广播、GATT 控制服务或原生 App。

后续建议在用户主动开启配对时启动单独的 GATT 服务，使用设备屏幕确认及加密绑定，配网阶段互斥。认证完成后，状态读取可调用 control_status_json，按 MTU 分块返回。写入使用 control_decode_key 校验命令，再交给与 HTTP 相同的按键队列。两个函数均不负责认证，解码本身也不会执行操作。接入前需验证 BLE、Wi-Fi、语音并发时的内部堆余量及绑定撤销流程。

参考 [浏览器定位权限](https://developer.mozilla.org/en-US/docs/Web/API/Geolocation/getCurrentPosition)、[Open-Meteo 天气](https://open-meteo.com/en/docs)、[城市搜索](https://open-meteo.com/en/docs/geocoding-api)、[IP 估算](https://ipapi.co/api/)。

# LeoOS 使用手册

[返回项目首页](../README.md) · [桌面设计](DESIGN.md) · [手机伴侣](COMPANION.md) · [语音与 MCP](XIAOZHI.md)

## 日常使用

- **天气预报**　桌面第二页第九项。首项按 KEY0 可直接选中，KEY2 打开。天气页用 KEY0 / KEY1 选择日期，KEY2 切换时段，长按 KEY2 切换五日总览。详见 [逐小时天气和县级搜索](WEATHER-HOURLY.md)。见 [天气应用与小智](FORECAST.md)。

- **桌面**　KEY0 / KEY1 前后选择，KEY2 打开，KEY3 快速进入课程表。课程表首页按 KEY3 返回桌面。其他应用按 KEY3 逐级返回。长按 KEY3 控制亮灭。
- **手机**　启动联网后扫码，长按 BOOT 查看二维码和 8 位 PIN。详见 [LeoOS Companion](COMPANION.md)。用同一网络的浏览器打开设备地址，可以直接选应用。只在可信局域网使用。BOOT 短按唤起语音。
- **网络监控**　显示本机连接状态、控制网址、信道和 RSSI。图表只采样前台显示时最近 48 秒的信号，不采集其他设备的流量。
- **文件浏览**　从 /sdcard/LEOOS 开始，KEY2 进入目录、KEY3 返回。显示 FAT 短文件名及字节数，每个目录最多列出 32 项。只读，不提供文件内容、删除、上传或公网下载。
- **语音助手**　说“你好小智”或短按 BOOT，提示音后说“打开课程表”“调低亮度”“熄屏”等本地口令。说“开始聊天”或在语音助手页按 KEY2 请求云端对话。KEY3 结束。KEY0 / KEY1 切换后台模式和悬浮窗。详见 [语音控制](XIAOZHI.md)。
- **系统信息**　显示 IDF 版本、内部可用内存、PSRAM、SD 容量和运行时间，KEY2 刷新容量。
- **系统设置**　KEY0 / KEY1 选择，KEY2 轮换亮度、开关自动调光或打开 WiFi 网络列表。原课程表菜单仍保留。亮度选项仅在当前运行周期有效。

- **环境监测**　从系统设置继续按 KEY1 进入第二页。显示 AP3216C 估算照度和 48 秒相对趋势，PS、IR 为原始计数。无效数据用 -- 表示。
- **姿态监测**　显示 QMA6100P 三轴读数、俯仰与横滚估值、摇动和冲击计数。默认自动旋转。KEY0 / KEY1 每次手动转 90° 并锁定，KEY2 锁定当前方向或恢复自动。设置仅在本次通电有效。平放、翻面经过水平位置时保持原方向。加速度计无法识别绕重力轴的转动。
- **交互**　自动调光沿用原始 ALS 阈值。熄屏时靠近或静止后突然移动可短时唤醒，30 秒无操作再次熄屏。轻拿、碰桌等可能漏触发或误触发。语音页复用现有音频采样显示峰值，新功能不保存录音。传感器页面在本机显示，手机仅负责切换。

## 架构和边界

应用清单在 main/desktop.c，窗口状态、前台渲染和事件分派在 main/leo.inc。新增应用需同步 AppId、应用清单、布局、事件路由和 Web 命令。应用随固件编译，不能动态执行 SD 卡中的二进制文件。桌面用板厂例程附带的 LVGL 8.3.10，经过 RGB565 缓冲和原有 SPI 条带刷新路径输出。课程表保留原渲染器。LVGL 来源为 openedv/ATK-DNESP32S3-Board 的 36_bootloader 示例，许可证在 components/lvgl/LICENCE.txt。

main/storage.c 在初始化 LCD 前挂载 SD 卡。挂载失败不格式化。首次建 APPS、ASSETS、CACHE、CONFIG、LOGS 五个子目录。启动时在 LOGS 里独占新建 BOOT00.TXT 至 BOOT15.TXT 中第一个空位，全部存在或可用空间不足 1 MiB 时不写入。只记录版本、复位原因与可用空间。其他目录预留，当前未做离线课表缓存。换卡前请断电。

手机 POST /api/key 新增 desktop、timetable、network、files、ai、system、preferences、environment、motion、weather。GET /api/status 返回 app、focus（桌面零起始索引）和 page（课程表内部页）。远控中转允许直接切换桌面、课程表、网络、文件、系统信息、天气和两个监测页面，不开放语音、设置、确认键或文件数据。

固件基于 ESP-IDF 5.2，使用板载麦克风、扬声器和 microSD 卡槽。课表由你自己的 HTTPS 接口提供。**公开版跳过课表同步。需要课表时请配置自己的接口并重新编译。** 另附可选的 macOS 临时远控工具。

| 功能 | 当前行为 |
|---|---|
| 课表 | 按上海时间计算教学周，显示时钟、当日课程和下一节课。支持周视图、课程详情、按周变更教室 |
| 同步 | 联网后通过 NTP 校时，默认每 30 分钟拉取一次课表，失败后 2 分钟重试。未配置时跳过请求。已配置时首次课表请求结束后再启用云语音联网，即使首次请求失败也会启用 |
| 语音 | WakeNet 本地唤醒，MultiNet 7 本地识别固定口令。主动进入云端对话后，播报期间暂停上传麦克风音频，每次最多 6 轮或 120 秒 |
| 查课 | 小智通过 MCP 调用 `timetable.get_schedule`，读取板上已同步的单日或整周课表 |
| 日常操作 | 局域网手机控制、实体键、自动调光、靠近亮屏。换 WiFi 时用手机重新配网 |

验证范围及运行命令见 [测试说明](TESTING.md)。

## 课表接口

固件向配置的 URL 发起 GET 请求，期望 HTTP 200 和小于 64 KiB 的 JSON 响应。当前客户端没有登录流程。下面是虚构的示例数据，第 3 周教室从 A101 调整到 B202。

```json
{
  "ok": true,
  "data": {
    "settings": { "semester_start_date": "2026-09-07", "total_weeks": 18 },
    "context": {
      "effective_scope": { "major": "示例专业", "grade": "2026级", "class_name": "1班" }
    },
    "courses": [
      {
        "course_name": "高等数学",
        "teacher": "张老师",
        "weekday": 1,
        "start_time": "08:30",
        "end_time": "09:50",
        "location": "A101",
        "weeks": [1, 2, 3, 4],
        "changes": [{ "week": 3, "location": "B202" }]
      }
    ]
  }
}
```

- `semester_start_date` 为第 1 教学周首日，每 7 天进入下一周。`weekday` 从周一的 1 到周日的 7，时间用 24 小时制 `HH:MM`。
- `courses` 需要 1–64 条记录。某天没课时仍返回学期课程列表，由设备按星期和周次筛选。支持第 1–31 周，最多记录 128 条教室变更。
- 解析与日期计算见 [main/main.c](../main/main.c)，云端工具调用见 [main/dialogue.inc](../main/dialogue.inc)。

## 数据与隐私

- 如需使用小智，设备会向官方云发送设备标识以注册和连接。待机唤醒词在本地识别，本地口令不上传，进入云端对话后才发送对话语音。云端调用查课工具时可获得班级、课程、时间、教师和教室等信息。
- WiFi 凭据保存在本机 NVS，查课工具不返回配网凭据。当前未启用 Flash 加密。课表 URL 会编入固件，请勿在其中放置长期密钥，也不要公开含私人配置的固件、日志或构建目录。

## 在开发板上切换 WiFi

打开「系统设置 → WiFi 网络」，也可以从课程表菜单打开。KEY0 / KEY1 上下选择，KEY2 确认，KEY3 取消或返回。打开列表不会断网。选择已保存网络后再次按 KEY2 开始连接。选择当前网络并确认会重新连接，手机控制将暂时断开。列表中的“已保存”不代表目前在信号范围内。新网络、密码更新和隐藏网络使用手机输入。

- 最多保留 6 个不同 SSID，连接目标并取得 IP 后才持久化。相同 SSID 的新密码通过验证后更新。第七个不同网络成功加入会替换最久未成功连接的一项。旧固件的单网络记录仍保留用于回退。曾被覆盖的历史网络无法从单条旧记录恢复。
- 开机优先连接上次成功的网络。仅一个网络时等待 30 秒，多网络时每个最长试 18 秒。开机全部失败后进入一次限时配网，KEY3 可以取消。日常断线先尝试原网络，再循环其他已保存记录。以获取 IP 为成功标准，无法判断公共 WiFi 的网页登录状态。
- 设置页和配网页的手机操作需留意设备提示。局域网 /api/status 的 wifi 字段只包含 saved 数量、row 选中序号（-1 表示未开启列表）和 confirm 确认状态。WiFi 凭据保存在板载 NVS，未开启 Flash 加密。列表只显示名称，部分中文和符号可能受内置字库限制。

## 用手机添加或更新 WiFi

1. 在 WiFi 列表选择“添加或更新网络”，按 KEY2。列表已满时先核对替换提示。首次无配置或开机所有记录均失败，会自动进入配网。
2. 连接屏幕显示的 Timetable-xxxx。每次开启都会生成 12 位新密码，只允许一台设备连接。手机提示无互联网时选择保持连接。
3. 在浏览器地址栏输入 http://192.168.4.1 。若页面未打开，检查手机仍在该热点上，使用 HTTP 并暂时暂停会接管本地地址的 VPN。
4. 从列表选择 2.4 GHz 个人网络，或手动输入名称。支持 WPA2/WPA3，名称 1–32 字节，密码 8–63 字节。点击“连接并保存”。不支持开放网络、企业认证或网页认证。
5. 热点关闭后观察课表屏幕。设备在 25 秒内关联目标网络并取得 IP 后才保存。若失败，恢复旧配置。首次配网没有旧配置时可长按 KEY2 重试。取得 IP 不保证公网可用，检查主页最近同步时间确认课表已刷新。

在配网页按 KEY3 可取消。5 分钟未提交会自动退出，恢复原网络。热点期间课表同步暂停。正常使用时配网页关闭。网页使用热点内的 HTTP，热点由 WPA2 保护。新网络存于设备本地 NVS，没有启用 Flash 加密。旧固件存下的 WiFi 参数可能仍留在驱动存储中。转让设备前清理个人数据。

## 蓝牙配网

1. 在 WiFi 网络列表选择“添加或更新网络”，等待屏幕出现热点名、12 位密码及 BLE 设备名。屏幕底部若仅显示 KEY3，使用上面的热点流程。
2. 在手机打开乐鑫 ESP BLE Provisioning（[iOS](https://apps.apple.com/us/app/esp-ble-provisioning/id1473590141) 或 [Android](https://play.google.com/store/apps/details?id=com.espressif.provble)），选择手动搜索 BLE 设备。匹配屏幕上的 PROV_XXXX，选择 Security 1。PoP 填屏幕本次显示的 12 位热点密码。不要使用日常控制的 8 位 PIN。
3. 从进入配网时扫描的列表选择 2.4 GHz WPA2/WPA3 网络并提交。蓝牙和热点二选一使用。屏幕提示已保存后等待返回原页面。若手机先断开，以设备显示的结果为准。
4. 五分钟未提交会自动退出。若连接失败，设备保留原配置。需要重新扫描时退出再进入。日常运行不广播配网服务。

本项目使用 [ESP-IDF 配网协议](https://docs.espressif.com/projects/esp-idf/en/v5.2/esp32s3/api-reference/provisioning/wifi_provisioning.html) 的 NimBLE、protocomm 和 Wi-Fi 配置端点，沿用本机先验证 DHCP 再存 NVS 的逻辑。

## 局域网控制

手机连接同一可信 Wi-Fi。课表运行时长按 BOOT 约 0.7 秒，查看网址和 8 位 PIN，20 秒后自动隐藏，按 KEY3 可提前关闭。请勿在上电时按住 BOOT。手机浏览器输入屏幕上的 HTTP 地址和 PIN。短按 BOOT 仍可使用语音。

页面由设备自身提供。只有 STA 联网后才启动，配网时暂停。请求限同一 IPv4 子网，Host 必须为设备 IPv4。HTTP 明文传输，请勿做公网映射。设备每次开机首次联网时随机生成 8 位控制码，断网重连保持不变，重启后长按 BOOT 查看新码。手机仅在页面内存中保留 PIN。连续五次认证失败后暂停认证 30 秒。

| 请求 | 用途 |
|---|---|
| GET / | 控制页面 |
| POST /api/weather | 保存天气坐标或发送 `clear` 清除位置，见 [Companion](COMPANION.md) |
| GET /api/status | 屏幕、页面、亮度、同步状态和 SD 挂载时的容量与可用字节数 |
| POST /api/key | 请求体为一个纯文本命令，202 表示进入主循环队列 |

上述 /api/ 路由均需请求头 `X-Control-Pin`。切换应用用 desktop、timetable、network、files、ai、system、preferences、environment、motion、weather。其他命令包括 weather_view、auto、power、home、menu、back、up、down、prev、next、ok、brighter、dimmer、sync、prev_week、next_week、mon 至 sun（三字母小写）、week 和 following。熄屏时先点亮屏幕。原菜单操作保持不变。

GPIO2 专用于 SD 片选，SPI2 与 LCD 共用。启动时先挂载 /sdcard，再初始化 LCD。无卡或挂载失败时继续运行，不格式化。插拔前关机，换卡后重新启动。

课表子页面 60 秒无操作回课表主页，熄屏时不会自动点亮。周课表的圆点表示课程数，右边是节数和第一节开始时间。详情页的条形格从第一周开始，绿色为有课周，橙色下划线为所选周。底部时间为最近同步成功的时间。亮度为 RGB565 软件调光，电源键直接切换背光。重启恢复默认亮度。首次连接需要联网校时和下载课表。同步失败会在两分钟后重试。

## 临时互联网控制

Mac 必须能通过同一局域网访问开发板。需要 Python 3.9+ 和 cloudflared，已安装 Swift 时还可显示网址二维码。

1. 双击 tools/start_remote.command 或在项目根目录运行 `python3 tools/remote_bridge.py`。可加 `--minutes 15` 设置 1 至 60 分钟的时长，默认 30 分钟。
2. 长按板上 BOOT，按终端提示输入屏幕的局域网 IP 和 8 位设备 PIN。终端不回显 PIN。地址变化后重新启动工具。
3. 用外网手机扫终端二维码或打开本次 HTTPS 网址，输入终端的 24 位临时码。请勿把网址和临时码一起分享。关闭手机页面仅断开当前浏览器，停止入口请在 Mac 按 Ctrl+C。
4. 保持 Mac 在线、唤醒，终端保持打开。临时入口由 [Cloudflare Quick Tunnels](https://developers.cloudflare.com/tunnel/get-started/quick-tunnels/) 提供，适合实验。Cloudflare 终止 HTTPS，可见临时码、按键和基本状态。设备 PIN 仅在局域网 HTTP 链路使用。仅在可信局域网运行。
5. 远端可控制亮灭、亮度、翻页、回到今天及同步。禁用菜单、确认、Wi-Fi 配置和任意转发。中转不返回课程内容、网络凭据或 SD 文件。一次启动生成一个随机临时码，关闭即失效。无需修改路由器或打开端口。

运行 `python3 -B tests/test_remote.py` 可在本机回环端口测试访问控制、命令限制、过期处理和目标地址检查。

## 课程表按键与感应

| 按键 | 短按 | 长按约 0.7 秒 |
|---|---|---|
| KEY0 / KEY1 | 主页及单日页切换前后一天，周课表、课程详情和菜单中上下选择 | 课表浏览时前后翻周 |
| KEY2 | 确认、详情 | 打开或关闭菜单 |
| KEY3 | 返回 | 熄屏或唤醒 |

熄屏后，任一实体键可唤醒。短按 **BOOT 键（GPIO0）** 可开始本地口令监听，对话中再按 BOOT 键可随时打断并保留当前页面。配网期间 KEY3 短按可取消。

- 开机默认自动调光。画面亮度为五档软件调光，背光通过 XL9555 开关。手机端亮度加减键 可转手动，进入菜单选“画面亮度”按确认切回自动。设置仅本次运行有效。
- 在 ALS&PS 上方几厘米停留约半秒后移开手。挥手点亮后 30 秒无操作再次熄屏，再挥手可续时，按键可结束临时查看。手动熄屏后有约 1.2 秒保护期。
- 自动模式下，课表已加载且环境持续很暗、无操作均满一分钟后熄屏。自然光恢复并稳定后重新亮屏。手动熄屏不因环境变亮而自动打开。传感器不可用时保留手动操作。
- main/board_input.c 负责按键输入，main/sensor_manager.c 负责传感器采集，main/sense.h 处理原始读数、迟滞和消抖。主机测试命令为 `cc -Imain tests/test_sense.c -o /tmp/timetable-sense && /tmp/timetable-sense`。
- 小智离线唤醒（“你好小智”）、半双工语音对话、课表查询（`timetable.get_schedule`）和设备控制（`leoos.control`）已集成启用，详见 `XIAOZHI.md`。

## 硬件连接 / 引脚

屏幕模块插在开发板 WIRELESS 接口上即可，无需飞线。
**注意：P5 端口要用跳线帽把 IO_SET 与 LCD_DC 相连**，否则 DC 信号不通、屏幕无显示。

| 信号 | 连接 |
|---|---|
| LCD MOSI (SDA) | IO11 |
| LCD SCK | IO12 |
| LCD MISO | IO13（SD MISO） |
| SD CS | IO2 |
| LCD CS | IO21 |
| LCD DC | IO40（经 P5 跳线帽 IO_SET↔LCD_DC） |
| LCD RST | XL9555 P1_2 |
| LCD PWR（背光） | XL9555 P1_3 |
| XL9555 I2C | SDA=IO41，SCL=IO42，地址 0x20 |

来源参考资料
- 正点原子官方仓库 openedv/ATK-DNESP32S3-Board 例程说明：
  https://github.com/openedv/atk-dnesp32s3-board/blob/HEAD/2_examples/2_Arduino/basic_routines/12_rtc/README.md
  （SPI_LCD: CS-IO21 / SCK-IO12 / SDA-IO11 / DC-IO40 跳线帽 / PWR-XL9555_P13 / RST-XL9555_P12；
  XL9555: IIC_SCL-IO42 / IIC_SDA-IO41）
- 《ESP32-S3使用指南—IDF版 V1.6》多章硬件资源表（博客园转载正点原子原文），
  如第二十二章 SPI_LCD 实验 https://www.cnblogs.com/zdyz/p/18893313
  （SPI_MOSI=GPIO11 / SPI_CLK=GPIO12 / SPI_MISO=GPIO13；ATK-MD0240 为
  320×240、ST7789V、SPI 接口；PWR 拉高才亮背光，RST 复位后需延时 120ms）
- XL9555 地址 0x20、寄存器表（0x02/0x03 输出、0x06/0x07 配置）：
  《ESP32-S3使用指南—IDF版》第十九章 IIC_EXIO 实验 https://juejin.cn/post/7502608144289906703

### 显示设置与排查

- ESP32-S3 的 RGB565 帧缓冲按小端存储。ST7789 配置为 LCD_RGB_DATA_ENDIAN_LITTLE，直接发送帧缓冲，无需再次交换字节。
- 本机横屏使用 swap_xy、MIRROR_X 关闭、MIRROR_Y 开启。
- 颜色反转：ST7789 通常需要 invert，本固件默认开启
  （`menuconfig → Timetable display → Invert LCD colors`），颜色不对就关掉。
- 方向/镜像：横屏用 swap_xy；画面镜像或上下颠倒时改
  `LCD_MIRROR_X / LCD_MIRROR_Y` 两个开关。
- SPI 时钟 40MHz：花屏就降到 20MHz（main.c 里 `pclk_hz`）。



## 字库与测试

在仓库根目录用本机 C 编译器运行按键、感应和配网输入测试。

```sh
cc -Imain tests/test_sense.c -o /tmp/timetable-sense && /tmp/timetable-sense
cc -Imain tests/testjoin.c -o /tmp/timetable-join && /tmp/timetable-join
```

[main/font16.h](../main/font16.h) 内置 16 像素 Noto Sans CJK SC 字库子集，字体许可见 [OFL.txt](../OFL.txt)。新课程或教师姓名缺字时，安装 Pillow，并用本地字体文件和课表接口响应重新生成字库后再编译。

```sh
python3 tools/gen_font.py NotoSansCJKsc-Regular.otf timetable.json
```

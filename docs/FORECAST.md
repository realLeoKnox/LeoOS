# LeoOS 天气预报

桌面顶部继续显示实况温度和天气图标。第九个应用“天气预报”放在第二页，和环境监测、姿态监测并排。手机控制台也有同名入口。

## 使用

本版默认打开今日详情。KEY0 / KEY1 切换日期，KEY2 切换时段，长按 KEY2 切换五日总览，KEY3 返回桌面。详见 [逐小时天气和县级搜索](WEATHER-HOURLY.md)。

## 小智

说“你好小智”，听到提示音后说“开始聊天”。进入对话后可以问“根据设备上的预报，明天要带伞吗”“未来五天哪天最冷”“今天平均湿度和当前湿度分别是多少”。

设备通过现有小智 WebSocket 注册 weather.get_forecast。调用参数为空对象，云端模型决定是否调用。工具只读取同一份内存快照，返回已保存地点的实况、接下来六小时预报、日期、逐日天气、低高温、降水概率、湿度、缓存年龄和过期状态。它不返回坐标，不更改位置，不额外访问天气服务。小智云端对话需要联网，工具被调用时云端会收到这些天气数据。没有位置或有效数据时返回说明。leoos.control 的 weather 动作可以打开页面。

## 升级和验证

现有离线语音版已具备匹配的分区和模型。保留原 sdkconfig、构建目录和控制码，加载原 ESP-IDF 5.2.5 环境后运行以下命令。全新工程需先按 README 配置课表地址、依赖并完整烧录模型。

```sh
export IDF_COMPONENT_MANAGER=0
idf.py -B voicebuild build
idf.py -B voicebuild -p /dev/cu.usbserial-140 app-flash monitor
```

串口 weather 日志应显示 HTTP 200 和 days=5，语音模型应有 39 条口令。可通过 tests/test_voice_mcp.py 运行主机端工具处理器及权限检查，tests/test_weather.py 模拟刷新、失败重试和清除位置。真实语音验收还需要用麦克风发问，并对照屏幕和回复，查看串口是否出现 mcp weather requested active=1。

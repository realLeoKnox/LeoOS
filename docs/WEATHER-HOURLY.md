# LeoOS 逐小时天气和县级搜索

## 打开天气

从桌面首项按 KEY0，再按 KEY2。也可以唤醒小智说“打开天气”，或在手机控制台点“天气预报”。默认进入今天详情。桌面仍显示天气和当前温度。

| 操作 | 功能 |
|---|---|
| KEY0 / KEY1 | 前一天 / 后一天。今天向前可循环到第五天 |
| 短按 KEY2 | 依次查看 00–05、06–11、12–17、18–23 点，再回到默认趋势 |
| 长按 KEY2 | 在五日总览和单日详情间切换 |
| KEY3 | 返回桌面 |
| 手机 | 用左右键换日、确认键切时段，点“五日总览 / 单日详情”切换视图 |

今天显示当前温度、天气、湿度、当日最低和最高温，以及从下一个整点开始的六小时预报。跨午夜时标记“跨日”。顶部的分钟数是距设备上次成功更新的时间。15 分钟降水量是模型在当前数据时段给出的累计量，单位毫米。它与未来每小时的降水概率不同。

切到其他日期，先看当天 02、06、10、14、18、22 时的采样趋势。上方是当日天气、低高温、平均湿度和最高降水概率。切换时段可看全部 24 个整点。薄荷绿折线表示温度，数值单位为摄氏度，纵向范围随可见数据自动调整。下方百分数和短条表示对应小时的降水概率，含雨雪，达到 50% 时使用琥珀色。竖屏额外显示逐小时天气文字。缺失信息标为 --。过期数据会显示提醒。

## 手机搜索

刷新控制台重新登录，在天气栏输入“兴城”“兴城市”或“葫芦岛市兴城市”。也可以搜上级城市“葫芦岛”，在下辖地区中点“兴城市 · 葫芦岛市 · 辽宁省”。输入后自动显示本地候选，支持常见繁体写法，如“興城”。若手机无法加载地名表，可输入 40.62,120.73 并点查询。选好地点后需要点“保存到设备”才会更改设备位置。

地名简繁匹配表由 tools/place_variants.py 按内置地名生成。普通构建无需额外依赖，更新地名表后可以安装 ICU 并把 uconv 加入 PATH，再运行该脚本更新网页匹配字符。

手机浏览器刷新控制台，登录后在天气栏输入“昆山”“昆山市”“江苏省苏州市昆山市”或“kunshan”。选择前核对上级行政区。同名地区分列，例如长安区分别列出石家庄市和西安市。选中后只是预览，点击“保存到设备”才更换板上位置。现有位置无需重新设置。

地名表随固件提供。首次查询由手机从设备加载压缩文件，在浏览器中搜索。没有本地匹配时，或主动点“搜索其他地区（联网）”，使用 [Open-Meteo Geocoding](https://open-meteo.com/en/docs/geocoding-api)。本地匹配可脱离互联网，查天气仍需互联网。县级搜索提供代表点，山区、水边或离城区较远时推荐使用手机定位或输入更接近实际地点的坐标。设备保存至小数点后两位。位置的保存、清除和 HTTPS 定位页见 COMPANION.md。

## 数据和小智

设备直接调用 [Open-Meteo Forecast API](https://open-meteo.com/en/docs)，地址为 `https://api.open-meteo.com/v1/forecast`。请求使用保存的 latitude、longitude，timezone=auto 和 forecast_days=5。

- current 包含 temperature_2m、weather_code、relative_humidity_2m、precipitation。
- hourly 包含 temperature_2m、precipitation_probability、weather_code。
- daily 包含 weather_code、temperature_2m_max、temperature_2m_min、precipitation_probability_max、relative_humidity_2m_mean。

一次响应包含实况估计、五日汇总和通常 120 个逐小时点。模型估计存在误差。设备每 30 分钟刷新，失败后 5 分钟重试。整点按预报地时区读取，遇夏令时重复小时保留第一个，缺失小时显示空值。旧数据跨日时请核对日期。应用和小智共享内存快照。小智的 weather.get_forecast 还会给出未来六小时的当地日期时间、温度、天气和降水概率。需要云端对话才能语音问答，工具不提供坐标。可以问“根据设备天气，接下来六小时哪段时间降水概率最高？”

## 维护

- 县市名称及坐标基础来自[和风天气城市列表](https://github.com/qwd/LocationList) China-City-List v202506200，按行政代码关联 [modood 行政区划数据](https://github.com/modood/Administrative-divisions-of-China) dist/pca-code.json，后者许可文件见 tools/pca-license.txt。快照共 3577 条记录，覆盖本次区划表中 397 个县级层级、名称以“市”结尾的代码。行政区划会调整，快照不能保证实时覆盖。
- 构建会直接嵌入 main/places.json.gz，不需要重新下载。要更新快照可运行 `python3 tools/build_places.py China-City-List-latest.csv pca-code.json`，然后运行 `node tests/test_places.cjs`。地名表 gzip 文件为 69532 字节，设备直接从 Flash 响应，解压和搜索在手机端。
- 在原工程的 ESP-IDF 5.2.5 环境下，保留原有配置和语音模型，运行 `idf.py -B voicebuild build` 和 `idf.py -B voicebuild -p /dev/cu.usbserial-140 app-flash monitor`。全新环境先按 ../README.md 准备依赖并设置自己的课表地址。正常串口输出应含 days=5 和 hours=120。

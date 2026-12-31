# 依赖、资源与数据来源

下列许可证和使用条款分别适用于对应的组件、字体或服务。

| 内容 | 来源与说明 |
| --- | --- |
| ESP-IDF | [Espressif ESP-IDF](https://github.com/espressif/esp-idf/tree/v5.2.5)，本工程验证版本为 5.2.5 |
| LVGL | [正点原子板卡示例](https://github.com/openedv/ATK-DNESP32S3-Board) 的 36_bootloader 示例所附 LVGL 8.3.10。见 [LVGL 许可](../components/lvgl/LICENCE.txt) |
| QR Code generator | LVGL 内置 Project Nayuki 的 C 实现，见 [源文件许可](../components/lvgl/src/extra/libs/qrcode/qrcodegen.c) |
| 中文字形 | [Noto Sans CJK SC](https://github.com/notofonts/noto-cjk) 的点阵子集，见 [SIL Open Font License](../OFL.txt) |
| 天气与在线地理编码 | [Open-Meteo](https://open-meteo.com/)，预览图中的气象数值由示例查询生成。使用服务时请查阅其 [条款](https://open-meteo.com/en/terms) |
| 内置地区索引 | [和风天气城市列表](https://github.com/qwd/LocationList)、[行政区划数据](https://github.com/modood/Administrative-divisions-of-China) 和 [区划数据许可](../tools/pca-license.txt)。见 [构建与更新方法](WEATHER-HOURLY.md) |
| 可选服务 | [小智](https://xiaozhi.me/) 用于云端语音对话，ipapi.co 用于手动触发的 IP 估算。可选远控工具使用 Cloudflare Quick Tunnels |

[语音依赖脚本](../tools/get_voice.py) 下载 ESP-SR 2.2.0、esp_audio_codec 2.5.0、esp_codec_dev 1.5.4、esp-dsp 1.6.0 和 dl_fft 0.2.0，并适配组件名和 IDF 版本判断。下载包及语音模型不随 Git 仓库分发。分发固件前请查阅各组件和模型的授权条件。

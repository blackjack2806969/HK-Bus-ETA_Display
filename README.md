# HK-Bus-ETA_Display

為 **Waveshare ESP32-S3-RLCD-4.2** 製作的香港巴士 ETA 顯示屏。

目前版本：**[v1.7](https://github.com/blackjack2806969/HK-Bus-ETA_Display/releases/tag/v1.7)**（見 [更新紀錄](CHANGELOG.md)；可回退至 [v1.6 原始碼](https://github.com/blackjack2806969/HK-Bus-ETA_Display/tree/22a91ee969192c338e49eef507e41821709a216e)）

## 畫面預覽

| Active Dashboard | Standby Weather Screen |
| --- | --- |
| ![Active Dashboard](docs/images/active-dashboard.png) | ![Standby Weather Screen](docs/images/standby-weather.png) |

以上為 v1.6 韌體以範例資料繪製、與 v1.7 版面相同的 400×300 原生畫面，並非 RLCD 實機照片。

## 硬件

- ESP32-S3-WROOM-1-N16R8（16MB Flash / 8MB PSRAM）
- ST7305 4.2" 黑白全反射 RLCD，橫向 400×300
- SHTC3 溫濕度感測器
- PCF85063 RTC
- 18650 電池及板載電壓量度

## 功能

- 三條可自訂巴士路線，每條顯示兩班 ETA
- 可在 `config.h` 設定最多四個每日路線切換時段
- 可在 `config.h` 設定最多六個每日運作時段
- 運作時段以外關閉 Wi-Fi 並進入定時 Light Sleep；提早喚醒會保持離線並重新等待
- 休息畫面顯示月亮、Zzz、電量，以及有資料時的日期、每日最低／最高溫度及天氣圖示
- 直接驅動 ST7305 RLCD，不需要 Chrome 或另一部電腦
- 400×300 原生黑白 UI
- 香港天文台即時室外溫度、相對濕度及天氣圖示
- PCF85063 RTC；有網絡時以 NTP 校時
- 雨暴及熱帶氣旋警告只顯示在運作畫面；更新失敗時保留上次警告並標示 `STALE WARNING`
- 18650 電量顯示
- 板載 SHTC3 保持 sleep，不再週期性讀取室內溫濕度
- 原本的 HTML/CSS 設計稿保留在 `hkbus_eta/data`

## Arduino IDE

官方要求 **Arduino-ESP32 3.3.0 或以上**。

### Libraries

在 Arduino Library Manager 安裝：

- `ArduinoJson` 7.x
- `U8g2` **2.36.19**（已測試），使用內建 ST7305 300×400 硬件 SPI 驅動

### Board 設定

- Board：`ESP32S3 Dev Module`
- 使用與板卡及現有韌體相符的 Flash、PSRAM 和 USB 設定
- 現有應用程式分區上限為 **1,310,720 bytes**

實物到手後，以 Waveshare `Tools-Configuration.png` 再核對 Arduino IDE 選項。

## 設定 Wi-Fi 及巴士站

1. 複製 `hkbus_eta/config.example.h` 為 `hkbus_eta/config.h`。
2. 填入 Wi-Fi SSID／密碼。
3. 填入三條路線各自的 KMB/LWB stop ID。
4. 如有需要，以 `SCHEDULE_SLOT_COUNT` 及 `SLOT_*` 設定每日路線切換時段。
5. `HKO_TEMPERATURE_STATION` 預設為天文台「打鼓嶺」測站。
6. `config.h` 已加入 `.gitignore`，不會上載密碼到 GitHub。

```cpp
#define WIFI_SSID "你的 Wi-Fi"
#define WIFI_PASSWORD "你的密碼"
#define ROUTE_1 "A43"
#define STOP_ID_1 "巴士站 ID"
#define HKO_TEMPERATURE_STATION "打鼓嶺"
```

如需啟用定時 Light Sleep，在 `config.h` 將 `ENABLE_SCHEDULED_LIGHT_SLEEP` 設為 `1`，並保留 `ENABLE_LIGHT_SLEEP_QUICK_TEST` 及 `ENABLE_STANDBY_CPU_SCALING` 為 `0`。公開模板預設不啟用 Light Sleep。以下為運作時段設定範例：

```cpp
#define ACTIVE_WINDOW_1_START_HOUR 2
#define ACTIVE_WINDOW_1_START_MINUTE 30
#define ACTIVE_WINDOW_1_END_HOUR 4
#define ACTIVE_WINDOW_1_END_MINUTE 0
#define ACTIVE_WINDOW_2_START_HOUR 6
#define ACTIVE_WINDOW_2_START_MINUTE 0
#define ACTIVE_WINDOW_2_END_HOUR 9
#define ACTIVE_WINDOW_2_END_MINUTE 0
```

定時 Light Sleep 啟用後，運作期間使用 HPM（標稱 32 Hz），休息期間使用 LPM（標稱 1 Hz）。可在 `hkbus_eta.ino` 將 `ENABLE_RLCD_LOW_POWER_MODE` 設為 `0`，保留定時 Light Sleep 並全程使用 HPM。實際續航改善仍待量度。

休息前只繪製一次畫面，跨午夜也不會更新。優先顯示今日有效預報，否則使用最早的有效未來預報及其實際日期。休息時段完全斷電後重新開機，如果時間有效、Wi-Fi 已連接而且沒有可用預報，裝置會額外嘗試取得一次預報再休眠。

## 編譯

用 Arduino IDE 開啟：

```text
hkbus_eta/hkbus_eta.ino
```

按 Verify 編譯，再用 USB-C Upload。此 native 版本不需要 LittleFS upload。

## 資料來源

- 九巴／龍運 ETA：`https://data.etabus.gov.hk`
- 香港天文台即時天氣及警告：`https://data.weather.gov.hk`
- 室外溫度：天文台 `rhrread` 指定測站
- 室外相對濕度：天文台 `rhrread` 提供的「香港天文台」數值
- 即時天氣：每個運作時段首次連線後更新，有限次重試，Open-Meteo 作後備
- 每日預報：天文台 `fnd`，按香港日期更新並暫存在 RAM
- 警告摘要：每個運作時段開始時及運作期間每 30 分鐘更新
- 板載 SHTC3 保持休眠
- 時鐘：NTP + 板載 PCF85063

## 上游硬件資料

- [Waveshare 官方產品文件](https://docs.waveshare.com/ESP32-S3-RLCD-4.2)
- [Waveshare 官方 Arduino examples](https://github.com/waveshareteam/ESP32-S3-RLCD-4.2)

ADC 實作源自 Waveshare Apache-2.0 example；原始授權見
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。

## License

本專案原創部分採用 [MIT](LICENSE)。

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <sys/time.h>

#include <SPI.h>
#include <U8g2lib.h>
#include "adc_bsp.h"

#define DEBUG_FORCE_ACTIVE 0
#define ENABLE_RLCD_LOW_POWER_MODE 1

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#ifndef HKO_TEMPERATURE_STATION
#define HKO_TEMPERATURE_STATION "打鼓嶺"
#endif

#ifndef ACTIVE_WINDOW_COUNT
#define ACTIVE_WINDOW_COUNT 2
#endif
#ifndef ENABLE_STANDBY_CPU_SCALING
#define ENABLE_STANDBY_CPU_SCALING 0
#endif
#ifndef ENABLE_SCHEDULED_LIGHT_SLEEP
#define ENABLE_SCHEDULED_LIGHT_SLEEP 0
#endif
#ifndef ENABLE_LIGHT_SLEEP_QUICK_TEST
#define ENABLE_LIGHT_SLEEP_QUICK_TEST 0
#endif
#ifndef LIGHT_SLEEP_QUICK_TEST_SECONDS
#define LIGHT_SLEEP_QUICK_TEST_SECONDS 30
#endif
#ifndef LIGHT_SLEEP_TEST_UNPLUG_DELAY_SECONDS
#define LIGHT_SLEEP_TEST_UNPLUG_DELAY_SECONDS 20
#endif
#ifndef ACTIVE_CPU_MHZ
#define ACTIVE_CPU_MHZ 240
#endif
#ifndef STANDBY_CPU_MHZ
#define STANDBY_CPU_MHZ 80
#endif
#ifndef ACTIVE_WINDOW_1_START_HOUR
#define ACTIVE_WINDOW_1_START_HOUR 2
#define ACTIVE_WINDOW_1_START_MINUTE 30
#define ACTIVE_WINDOW_1_END_HOUR 4
#define ACTIVE_WINDOW_1_END_MINUTE 0
#define ACTIVE_WINDOW_2_START_HOUR 6
#define ACTIVE_WINDOW_2_START_MINUTE 0
#define ACTIVE_WINDOW_2_END_HOUR 9
#define ACTIVE_WINDOW_2_END_MINUTE 0
#endif
#ifndef ACTIVE_WINDOW_3_START_HOUR
#define ACTIVE_WINDOW_3_START_HOUR 0
#define ACTIVE_WINDOW_3_START_MINUTE 0
#define ACTIVE_WINDOW_3_END_HOUR 0
#define ACTIVE_WINDOW_3_END_MINUTE 0
#endif
#ifndef ACTIVE_WINDOW_4_START_HOUR
#define ACTIVE_WINDOW_4_START_HOUR 0
#define ACTIVE_WINDOW_4_START_MINUTE 0
#define ACTIVE_WINDOW_4_END_HOUR 0
#define ACTIVE_WINDOW_4_END_MINUTE 0
#endif
#ifndef ACTIVE_WINDOW_5_START_HOUR
#define ACTIVE_WINDOW_5_START_HOUR 0
#define ACTIVE_WINDOW_5_START_MINUTE 0
#define ACTIVE_WINDOW_5_END_HOUR 0
#define ACTIVE_WINDOW_5_END_MINUTE 0
#endif
#ifndef ACTIVE_WINDOW_6_START_HOUR
#define ACTIVE_WINDOW_6_START_HOUR 0
#define ACTIVE_WINDOW_6_START_MINUTE 0
#define ACTIVE_WINDOW_6_END_HOUR 0
#define ACTIVE_WINDOW_6_END_MINUTE 0
#endif

// Unused schedule slots may be omitted from config.h.
#ifndef SCHEDULE_SLOT_COUNT
#define SCHEDULE_SLOT_COUNT 1
#endif
#ifndef SLOT_2_START_HOUR
#define SLOT_2_START_HOUR 0
#define SLOT_2_START_MINUTE 0
#define SLOT_2_ROUTE_1 ""
#define SLOT_2_STOP_ID_1 ""
#define SLOT_2_ROUTE_2 ""
#define SLOT_2_STOP_ID_2 ""
#define SLOT_2_ROUTE_3 ""
#define SLOT_2_STOP_ID_3 ""
#endif
#ifndef SLOT_3_START_HOUR
#define SLOT_3_START_HOUR 0
#define SLOT_3_START_MINUTE 0
#define SLOT_3_ROUTE_1 ""
#define SLOT_3_STOP_ID_1 ""
#define SLOT_3_ROUTE_2 ""
#define SLOT_3_STOP_ID_2 ""
#define SLOT_3_ROUTE_3 ""
#define SLOT_3_STOP_ID_3 ""
#endif
#ifndef SLOT_4_START_HOUR
#define SLOT_4_START_HOUR 0
#define SLOT_4_START_MINUTE 0
#define SLOT_4_ROUTE_1 ""
#define SLOT_4_STOP_ID_1 ""
#define SLOT_4_ROUTE_2 ""
#define SLOT_4_STOP_ID_2 ""
#define SLOT_4_ROUTE_3 ""
#define SLOT_4_STOP_ID_3 ""
#endif

constexpr int SCREEN_W = 400;
constexpr int SCREEN_H = 300;
constexpr uint8_t SHTC3_ADDR = 0x70;
constexpr uint8_t RTC_ADDR = 0x51;
constexpr uint32_t DATA_REFRESH_MS = 60000;
constexpr uint32_t WARNING_REFRESH_MS = 30UL * 60UL * 1000UL;
constexpr uint8_t WEATHER_ATTEMPTS = 2;
constexpr gpio_num_t DISPLAY_SCK_PIN = GPIO_NUM_11;
constexpr gpio_num_t DISPLAY_MOSI_PIN = GPIO_NUM_12;
constexpr gpio_num_t DISPLAY_DC_PIN = GPIO_NUM_5;
constexpr gpio_num_t DISPLAY_CS_PIN = GPIO_NUM_40;
constexpr gpio_num_t DISPLAY_RST_PIN = GPIO_NUM_41;
struct ActiveWindow { uint16_t startMinute; uint16_t endMinute; };
constexpr ActiveWindow activeWindows[6] = {
  {(uint16_t)(ACTIVE_WINDOW_1_START_HOUR * 60 + ACTIVE_WINDOW_1_START_MINUTE),
   (uint16_t)(ACTIVE_WINDOW_1_END_HOUR * 60 + ACTIVE_WINDOW_1_END_MINUTE)},
  {(uint16_t)(ACTIVE_WINDOW_2_START_HOUR * 60 + ACTIVE_WINDOW_2_START_MINUTE),
   (uint16_t)(ACTIVE_WINDOW_2_END_HOUR * 60 + ACTIVE_WINDOW_2_END_MINUTE)},
  {(uint16_t)(ACTIVE_WINDOW_3_START_HOUR * 60 + ACTIVE_WINDOW_3_START_MINUTE),
   (uint16_t)(ACTIVE_WINDOW_3_END_HOUR * 60 + ACTIVE_WINDOW_3_END_MINUTE)},
  {(uint16_t)(ACTIVE_WINDOW_4_START_HOUR * 60 + ACTIVE_WINDOW_4_START_MINUTE),
   (uint16_t)(ACTIVE_WINDOW_4_END_HOUR * 60 + ACTIVE_WINDOW_4_END_MINUTE)},
  {(uint16_t)(ACTIVE_WINDOW_5_START_HOUR * 60 + ACTIVE_WINDOW_5_START_MINUTE),
   (uint16_t)(ACTIVE_WINDOW_5_END_HOUR * 60 + ACTIVE_WINDOW_5_END_MINUTE)},
  {(uint16_t)(ACTIVE_WINDOW_6_START_HOUR * 60 + ACTIVE_WINDOW_6_START_MINUTE),
   (uint16_t)(ACTIVE_WINDOW_6_END_HOUR * 60 + ACTIVE_WINDOW_6_END_MINUTE)}
};

U8G2_ST7305_300X400_F_4W_HW_SPI display(U8G2_R1, DISPLAY_CS_PIN, DISPLAY_DC_PIN, DISPLAY_RST_PIN);
U8G2 *gfx = &display;

struct RouteData {
  const char *route;
  const char *stopId;
  int eta[3] = {-1, -1, -1};
};
struct ScheduleSlot {
  uint16_t startMinute;
  const char *route[3];
  const char *stopId[3];
};
enum WarningState { NORMAL, RAIN_AMBER, RAIN_RED, RAIN_BLACK, TC1, TC3, TC8, TC9, TC10 };
enum WeatherVisual : uint8_t {
  WEATHER_CLEAR, WEATHER_PARTLY, WEATHER_CLOUDY, WEATHER_RAIN, WEATHER_THUNDER, WEATHER_UNKNOWN
};
struct DailyForecast {
  uint32_t date = 0;
  int8_t minimum = 0;
  int8_t maximum = 0;
  WeatherVisual visual = WEATHER_UNKNOWN;
};
RouteData routes[3] = {
  {SLOT_1_ROUTE_1, SLOT_1_STOP_ID_1},
  {SLOT_1_ROUTE_2, SLOT_1_STOP_ID_2},
  {SLOT_1_ROUTE_3, SLOT_1_STOP_ID_3}
};
const ScheduleSlot scheduleSlots[4] = {
  {(uint16_t)(SLOT_1_START_HOUR * 60 + SLOT_1_START_MINUTE),
   {SLOT_1_ROUTE_1, SLOT_1_ROUTE_2, SLOT_1_ROUTE_3},
   {SLOT_1_STOP_ID_1, SLOT_1_STOP_ID_2, SLOT_1_STOP_ID_3}},
  {(uint16_t)(SLOT_2_START_HOUR * 60 + SLOT_2_START_MINUTE),
   {SLOT_2_ROUTE_1, SLOT_2_ROUTE_2, SLOT_2_ROUTE_3},
   {SLOT_2_STOP_ID_1, SLOT_2_STOP_ID_2, SLOT_2_STOP_ID_3}},
  {(uint16_t)(SLOT_3_START_HOUR * 60 + SLOT_3_START_MINUTE),
   {SLOT_3_ROUTE_1, SLOT_3_ROUTE_2, SLOT_3_ROUTE_3},
   {SLOT_3_STOP_ID_1, SLOT_3_STOP_ID_2, SLOT_3_STOP_ID_3}},
  {(uint16_t)(SLOT_4_START_HOUR * 60 + SLOT_4_START_MINUTE),
   {SLOT_4_ROUTE_1, SLOT_4_ROUTE_2, SLOT_4_ROUTE_3},
   {SLOT_4_STOP_ID_1, SLOT_4_STOP_ID_2, SLOT_4_STOP_ID_3}}
};
int activeScheduleSlot = -1;
float localTemp = NAN, localHumidity = NAN;
const char *weatherSource = "NO DATA";
WeatherVisual weatherVisual = WEATHER_PARTLY;
WarningState warningState = NORMAL;
bool warningStale = false;
uint32_t lastDataRefresh = 0;
uint32_t lastWarningRefresh = 0;
uint8_t currentWeatherAttempts = WEATHER_ATTEMPTS;
DailyForecast dailyForecast[2];  // Earliest two usable dates, ordered by Hong Kong date.
uint32_t forecastRequestDate = 0;
uint8_t forecastAttempts = 0;
int lastDrawnMinute = -1;
bool standbyMode = false;
bool lightSleepQuickTestComplete = false;

void refreshData(bool deferForecast = false);

uint8_t bcdToDec(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
uint8_t decToBcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

bool applyRouteSchedule(const tm &now) {
  int slotCount = constrain((int)SCHEDULE_SLOT_COUNT, 1, 4);
  int minuteOfDay = now.tm_hour * 60 + now.tm_min;
  int selected = -1;
  int bestStart = -1;

  for (int i = 0; i < slotCount; ++i) {
    if (scheduleSlots[i].startMinute <= minuteOfDay &&
        scheduleSlots[i].startMinute > bestStart) {
      selected = i;
      bestStart = scheduleSlots[i].startMinute;
    }
  }
  // Before the first start time, continue using the final slot from yesterday.
  if (selected < 0) {
    for (int i = 0; i < slotCount; ++i) {
      if (scheduleSlots[i].startMinute > bestStart) {
        selected = i;
        bestStart = scheduleSlots[i].startMinute;
      }
    }
  }
  if (selected == activeScheduleSlot) return false;

  activeScheduleSlot = selected;
  for (int i = 0; i < 3; ++i) {
    routes[i].route = scheduleSlots[selected].route[i];
    routes[i].stopId = scheduleSlots[selected].stopId[i];
    routes[i].eta[0] = routes[i].eta[1] = routes[i].eta[2] = -1;
  }
  Serial.printf("Route schedule switched to slot %d at %02d:%02d\n",
                selected + 1, now.tm_hour, now.tm_min);
  return true;
}

void putShtc3ToSleep() {
  Wire.beginTransmission(SHTC3_ADDR);
  Wire.write(0xB0); Wire.write(0x98);
  Wire.endTransmission();
}

bool readRtc(tm &v) {
  Wire.beginTransmission(RTC_ADDR); Wire.write(0x04);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(RTC_ADDR, (uint8_t)7) != 7) return false;
  v = {};
  v.tm_sec = bcdToDec(Wire.read() & 0x7F);
  v.tm_min = bcdToDec(Wire.read() & 0x7F);
  v.tm_hour = bcdToDec(Wire.read() & 0x3F);
  v.tm_mday = bcdToDec(Wire.read() & 0x3F);
  v.tm_wday = bcdToDec(Wire.read() & 7);
  v.tm_mon = bcdToDec(Wire.read() & 0x1F) - 1;
  v.tm_year = bcdToDec(Wire.read()) + 100;
  return v.tm_year >= 120;
}

void writeRtc(const tm &v) {
  Wire.beginTransmission(RTC_ADDR); Wire.write(0x04);
  Wire.write(decToBcd(v.tm_sec)); Wire.write(decToBcd(v.tm_min));
  Wire.write(decToBcd(v.tm_hour)); Wire.write(decToBcd(v.tm_mday));
  Wire.write(decToBcd(v.tm_wday)); Wire.write(decToBcd(v.tm_mon + 1));
  Wire.write(decToBcd((v.tm_year + 1900) % 100)); Wire.endTransmission();
}

bool recoverStandbyClock(tm &now) {
  if (!readRtc(now)) return false;
  const timeval tv = {hongKongTimeToUtc(now), 0};
  settimeofday(&tv, nullptr);
  return getLocalTime(&now, 100);
}

bool isActiveWindow(const tm &now) {
  const int minuteOfDay = now.tm_hour * 60 + now.tm_min;
  const int windowCount = constrain((int)ACTIVE_WINDOW_COUNT, 1, 6);
  for (int i = 0; i < windowCount; ++i) {
    const uint16_t start = activeWindows[i].startMinute;
    const uint16_t end = activeWindows[i].endMinute;
    if (start == end) continue;
    if (start < end) {
      if (minuteOfDay >= start && minuteOfDay < end) return true;
    } else {
      // A window such as 23:00-01:00 crosses midnight.
      if (minuteOfDay >= start || minuteOfDay < end) return true;
    }
  }
  return false;
}

uint16_t nextWakeMinute(const tm &now) {
  const int minuteOfDay = now.tm_hour * 60 + now.tm_min;
  const int windowCount = constrain((int)ACTIVE_WINDOW_COUNT, 1, 6);
  uint16_t selectedStart = activeWindows[0].startMinute;
  int bestDelta = 24 * 60 + 1;
  for (int i = 0; i < windowCount; ++i) {
    if (activeWindows[i].startMinute == activeWindows[i].endMinute) continue;
    int delta = activeWindows[i].startMinute - minuteOfDay;
    if (delta <= 0) delta += 24 * 60;
    if (delta < bestDelta) {
      bestDelta = delta;
      selectedStart = activeWindows[i].startMinute;
    }
  }
  return selectedStart;
}

uint32_t secondsUntilWake(const tm &now, uint16_t wakeMinute) {
  int currentMinute = now.tm_hour * 60 + now.tm_min;
  int deltaMinutes = wakeMinute - currentMinute;
  if (deltaMinutes <= 0) deltaMinutes += 24 * 60;
  int32_t seconds = deltaMinutes * 60 - now.tm_sec + 1;
  return seconds > 0 ? (uint32_t)seconds : 1U;
}

class StartupForecastClient : public WiFiClientSecure {
 public:
  bool expired() const { return millis() - started >= 13000; }
  int available() override {
    return expired() ? 0 : WiFiClientSecure::available();
  }
  int read(uint8_t *buf, size_t size) override {
    return expired() ? -1 : WiFiClientSecure::read(buf, size);
  }
  uint8_t connected() override {
    return !expired() && WiFiClientSecure::connected();
  }
  size_t write(const uint8_t *buf, size_t size) override {
    return expired() ? 0 : WiFiClientSecure::write(buf, size);
  }

 private:
  const uint32_t started = millis();
};

bool getJsonWithClient(const String &url, JsonDocument &json, WiFiClientSecure &client,
                       uint16_t connectMs, uint16_t readMs) {
  client.setInsecure();
  HTTPClient http; http.setConnectTimeout(connectMs); http.setTimeout(readMs);
  http.useHTTP10(true);
  Serial.printf("HTTP GET: %s\n", url.c_str());
  if (!http.begin(client, url)) {
    Serial.println("HTTP begin failed");
    return false;
  }
  http.addHeader("Accept", "application/json");
  http.addHeader("User-Agent", "blackjack280-hkbus-eta-native/0.2");
  int code = http.GET();
  Serial.printf("HTTP status: %d\n", code);
  if (code != HTTP_CODE_OK) {
    if (code < 0) Serial.printf("HTTP error: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }
  String payload = http.getString();
  Serial.printf("HTTP payload: %u bytes\n", (unsigned)payload.length());
  http.end();
  if (!payload.length()) {
    Serial.println("HTTP payload is empty");
    return false;
  }
  DeserializationError error = deserializeJson(json, payload);
  if (error) Serial.printf("JSON error: %s\n", error.c_str());
  return !error;
}

bool getJson(const String &url, JsonDocument &json) {
  WiFiClientSecure client;
  return getJsonWithClient(url, json, client, 10000, 15000);
}

// Convert a Hong Kong local calendar time to Unix UTC without relying on
// timegm(), which is not exposed by every Arduino-ESP32 toolchain.
time_t hongKongTimeToUtc(const tm &v) {
  int year = v.tm_year + 1900;
  unsigned month = v.tm_mon + 1;
  const unsigned day = v.tm_mday;
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const unsigned yearOfEra = static_cast<unsigned>(year - era * 400);
  const unsigned dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  const int64_t daysSinceEpoch = static_cast<int64_t>(era) * 146097 + dayOfEra - 719468;
  return static_cast<time_t>(daysSinceEpoch * 86400LL + v.tm_hour * 3600LL +
                             v.tm_min * 60LL + v.tm_sec - 8 * 3600LL);
}

time_t parseEta(const char *iso) {
  if (!iso || strlen(iso) < 19) return 0;
  tm v = {};
  if (sscanf(iso, "%d-%d-%dT%d:%d:%d", &v.tm_year, &v.tm_mon, &v.tm_mday,
             &v.tm_hour, &v.tm_min, &v.tm_sec) != 6) return 0;
  v.tm_year -= 1900; v.tm_mon--;
  return hongKongTimeToUtc(v);
}

void fetchRoute(RouteData &route) {
  for (int &v : route.eta) v = -1;
  if (!strlen(route.stopId) || WiFi.status() != WL_CONNECTED) return;
  JsonDocument json;
  String url = "https://data.etabus.gov.hk/v1/transport/kmb/eta/" +
               String(route.stopId) + "/" + route.route + "/1";
  if (!getJson(url, json)) return;
  int index = 0;
  time_t now = time(nullptr);
  for (JsonObjectConst item : json["data"].as<JsonArrayConst>()) {
    if (index == 2) break;
    time_t arrival = parseEta(item["eta"]);
    long seconds = arrival - now;
    if (arrival && seconds >= -30) route.eta[index++] = max(0L, (seconds + 30) / 60);
  }
}

WeatherVisual hkoWeatherVisual(int icon) {
  if (icon == 50 || (icon >= 70 && icon <= 75) || icon == 77) return WEATHER_CLEAR;
  if (icon == 51 || icon == 52) return WEATHER_PARTLY;
  if (icon == 53 || icon == 54 || (icon >= 62 && icon <= 64)) return WEATHER_RAIN;
  if (icon == 65) return WEATHER_THUNDER;
  if (icon == 60 || icon == 61 || icon == 76 || (icon >= 83 && icon <= 85)) return WEATHER_CLOUDY;
  return WEATHER_UNKNOWN;
}

bool fetchOutdoorWeather() {
  if (WiFi.status() != WL_CONNECTED) return false;
  JsonDocument json;
  if (!getJson("https://data.weather.gov.hk/weatherAPI/opendata/weather.php"
               "?dataType=rhrread&lang=tc", json)) return false;

  float temperature = NAN;
  for (JsonObjectConst item : json["temperature"]["data"].as<JsonArrayConst>()) {
    const char *place = item["place"] | "";
    if (strcmp(place, HKO_TEMPERATURE_STATION) == 0) {
      if (item["value"].is<float>()) temperature = item["value"].as<float>();
      break;
    }
  }
  const JsonVariantConst humidity = json["humidity"]["data"][0]["value"];
  const float rh = humidity.is<float>() ? humidity.as<float>() : NAN;
  if (!isfinite(temperature) || !isfinite(rh) || rh < 0 || rh > 100) {
    Serial.println("HKO temperature or humidity unavailable");
    return false;
  }
  localTemp = temperature;
  localHumidity = rh;
  if (json["icon"].is<JsonArrayConst>() && json["icon"].size() > 0) {
    const WeatherVisual visual = hkoWeatherVisual(json["icon"][0].as<int>());
    if (visual != WEATHER_UNKNOWN) weatherVisual = visual;
  }
  weatherSource = "HKO";
  Serial.printf("HKO outdoor: %.1f C, %.1f %%\n", localTemp, localHumidity);
  return true;
}

bool fetchOpenMeteoWeather() {
  if (WiFi.status() != WL_CONNECTED) return false;
  JsonDocument json;
  // Sheung Shui coordinates; no account or API key is required.
  if (!getJson("https://api.open-meteo.com/v1/forecast"
               "?latitude=22.501&longitude=114.128"
               "&current=temperature_2m,relative_humidity_2m,weather_code"
               "&timezone=Asia%2FHong_Kong&forecast_days=1", json)) return false;
  JsonObjectConst current = json["current"].as<JsonObjectConst>();
  if (current.isNull() || current["temperature_2m"].isNull() ||
      current["relative_humidity_2m"].isNull()) return false;
  localTemp = current["temperature_2m"].as<float>();
  localHumidity = current["relative_humidity_2m"].as<float>();
  int code = current["weather_code"] | 2;
  if (code == 0) weatherVisual = WEATHER_CLEAR;
  else if (code == 1 || code == 2) weatherVisual = WEATHER_PARTLY;
  else if (code == 3 || code == 45 || code == 48) weatherVisual = WEATHER_CLOUDY;
  else if (code >= 95) weatherVisual = WEATHER_THUNDER;
  else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) weatherVisual = WEATHER_RAIN;
  else weatherVisual = WEATHER_CLOUDY;
  weatherSource = "OPEN-METEO";
  Serial.printf("Open-Meteo outdoor: %.1f C, %.1f %%\n", localTemp, localHumidity);
  return true;
}

uint32_t forecastDateKey(const tm &date) {
  return (date.tm_year + 1900) * 10000U + (date.tm_mon + 1) * 100U + date.tm_mday;
}

const DailyForecast *standbyForecast(uint32_t date) {
  for (const DailyForecast &forecast : dailyForecast) {
    if (forecast.date && forecast.date >= date) return &forecast;
  }
  return nullptr;
}

bool cacheDailyForecast(JsonArrayConst rows, const tm &today) {
  const uint32_t todayKey = forecastDateKey(today);
  DailyForecast next[2];
  // Keep the two earliest distinct dates, with new data replacing the same date.
  const auto keep = [&](const DailyForecast &entry) {
    if (entry.date < todayKey) return;
    if (entry.date == next[0].date) next[0] = entry;
    else if (!next[0].date || entry.date < next[0].date) {
      next[1] = next[0];
      next[0] = entry;
    } else if (!next[1].date || entry.date <= next[1].date) next[1] = entry;
  };
  for (const DailyForecast &cached : dailyForecast) keep(cached);

  bool received = false;
  for (JsonObjectConst row : rows) {
    const char *date = row["forecastDate"] | "";
    if (strlen(date) != 8 || strspn(date, "0123456789") != 8) continue;
    const uint32_t key = strtoul(date, nullptr, 10);
    if (key < todayKey) continue;
    tm parsed = {};
    parsed.tm_year = (int)(key / 10000) - 1900;
    parsed.tm_mon = (int)(key / 100 % 100) - 1;
    parsed.tm_mday = key % 100;
    parsed.tm_hour = 12;
    parsed.tm_isdst = -1;
    if (mktime(&parsed) == (time_t)-1 || forecastDateKey(parsed) != key) continue;
    const JsonVariantConst low = row["forecastMintemp"]["value"];
    const JsonVariantConst high = row["forecastMaxtemp"]["value"];
    const JsonVariantConst icon = row["ForecastIcon"];
    if (!low.is<float>() || !high.is<float>() || !icon.is<int>()) {
      if (DEBUG_FORCE_ACTIVE) Serial.printf("[forecast] %s rejected: missing or mistyped temperature/icon\n", date);
      continue;
    }

    const float minimum = low.as<float>(), maximum = high.as<float>();
    const WeatherVisual visual = hkoWeatherVisual(icon.as<int>());
    if (!isfinite(minimum) || !isfinite(maximum) ||
        minimum < -99 || maximum > 99 || minimum > maximum ||
        visual == WEATHER_UNKNOWN) {
      if (DEBUG_FORCE_ACTIVE) Serial.printf("[forecast] %s rejected: invalid range or unsupported icon (%d)\n",
                                           date, icon.as<int>());
      continue;
    }

    keep({key, (int8_t)lroundf(minimum), (int8_t)lroundf(maximum), visual});
    received = true;
  }
  if (!received) return false;
  dailyForecast[0] = next[0];
  dailyForecast[1] = next[1];
  return true;
}

bool fetchDailyForecast(const tm &today, bool startup) {
  const char *url = "https://data.weather.gov.hk/weatherAPI/opendata/weather.php?dataType=fnd&lang=tc";
  if (DEBUG_FORCE_ACTIVE) Serial.printf("[forecast] Request for HK date %lu\n", (unsigned long)forecastDateKey(today));
  JsonDocument json;
  if (startup) {
    StartupForecastClient client;
    client.setHandshakeTimeout(5);
    if (!getJsonWithClient(url, json, client, 4000, 4000) || client.expired()) return false;
  } else if (!getJson(url, json)) {
    if (DEBUG_FORCE_ACTIVE) Serial.printf("[forecast] Request/JSON failed; cached dates=%lu,%lu; standby lookup=%s\n",
                                         (unsigned long)dailyForecast[0].date, (unsigned long)dailyForecast[1].date,
                                         standbyForecast(forecastDateKey(today)) ? "usable cache" : "no current/future cache");
    return false;
  }
  const JsonArrayConst rows = json["weatherForecast"].as<JsonArrayConst>();
  const bool ready = cacheDailyForecast(rows, today);
  if (DEBUG_FORCE_ACTIVE) {
    const auto *selected = standbyForecast(forecastDateKey(today));
    Serial.printf("[forecast] JSON OK; rows=%u; first=%s; cache=%lu,%lu; accepted=%d\n",
                  (unsigned)rows.size(), json["weatherForecast"][0]["forecastDate"] | "(none)",
                  (unsigned long)dailyForecast[0].date, (unsigned long)dailyForecast[1].date,
                  (int)ready);
    if (selected) Serial.printf("[forecast] Standby date: %lu\n", (unsigned long)selected->date);
    else Serial.println("[forecast] Standby unavailable: no valid current or future forecast cached");
  }
  return ready;
}

bool parseWarningSummary(JsonObjectConst summary, WarningState &state) {
  if (summary.isNull()) return false;
  WarningState rain = NORMAL, typhoon = NORMAL;
  for (JsonPairConst item : summary) {
    const char *key = item.key().c_str();
    JsonObjectConst entry = item.value().as<JsonObjectConst>();
    const char *code = entry["code"].as<const char *>();
    JsonVariantConst action = entry["actionCode"];
    if (key[0] != 'W' || !code || !*code ||
        (!action.isNull() && !action.is<const char *>())) return false;
    const bool rainEntry = strcmp(key, "WRAIN") == 0;
    const bool typhoonEntry = strcmp(key, "WTCSGNL") == 0;
    const bool cancelled = strcmp(action | "", "CANCEL") == 0;
    if ((rainEntry || typhoonEntry) && !action.isNull() && !cancelled &&
        strcmp(action | "", "ISSUE") != 0) return false;

    if (rainEntry) {
      if (strcmp(code, "WRAINB") == 0) rain = RAIN_BLACK;
      else if (strcmp(code, "WRAINR") == 0) rain = RAIN_RED;
      else if (strcmp(code, "WRAINA") == 0) rain = RAIN_AMBER;
      else return false;
      if (cancelled) rain = NORMAL;
    } else if (typhoonEntry) {
      if (strcmp(code, "TC10") == 0) typhoon = TC10;
      else if (strcmp(code, "TC9") == 0) typhoon = TC9;
      else if (strcmp(code, "TC8NE") == 0 || strcmp(code, "TC8SE") == 0 ||
               strcmp(code, "TC8NW") == 0 || strcmp(code, "TC8SW") == 0) typhoon = TC8;
      else if (strcmp(code, "TC3") == 0) typhoon = TC3;
      else if (strcmp(code, "TC1") == 0) typhoon = TC1;
      else if (strcmp(code, "CANCEL") != 0) return false;
      if (cancelled) typhoon = NORMAL;
    }
  }
  state = rain != NORMAL ? rain : typhoon;
  return true;
}

void fetchWarnings() {
  JsonDocument json;
  warningStale = WiFi.status() != WL_CONNECTED ||
                 !getJson("https://data.weather.gov.hk/weatherAPI/opendata/weather.php"
                          "?dataType=warnsum&lang=tc", json) ||
                 !parseWarningSummary(json.as<JsonObjectConst>(), warningState);
}

void centered(const char *text, int x, int width, int y) {
  gfx->drawUTF8(x + max(0, (width - gfx->getUTF8Width(text)) / 2), y, text);
}

void drawBoldUTF8(int x, int y, const char *text) {
  gfx->drawUTF8(x, y, text);
  gfx->drawUTF8(x + 1, y, text);
}

void drawBoldStr(int x, int y, const char *text) {
  gfx->drawStr(x, y, text);
  gfx->drawStr(x + 1, y, text);
}

void drawWeatherCondition(int cx, int cy, WeatherVisual visual, int scale) {
  if (visual == WEATHER_CLEAR || visual == WEATHER_PARTLY) {
    int sx = visual == WEATHER_CLEAR ? cx : cx - 10 * scale;
    int sy = visual == WEATHER_CLEAR ? cy : cy - 9 * scale;
    gfx->drawDisc(sx, sy, 12 * scale);
    for (int a = 0; a < 360; a += 45) {
      float r = a * PI / 180.0f;
      gfx->drawLine(sx + cos(r) * 17 * scale, sy + sin(r) * 17 * scale,
                    sx + cos(r) * 22 * scale, sy + sin(r) * 22 * scale);
    }
    if (visual == WEATHER_CLEAR) return;
  }

  gfx->setDrawColor(0);
  gfx->drawDisc(cx + 7 * scale, cy + 8 * scale, 18 * scale);
  gfx->drawDisc(cx - 9 * scale, cy + 12 * scale, 13 * scale);
  gfx->setDrawColor(1);
  for (int stroke = 0; stroke < scale; ++stroke) {
    gfx->drawCircle(cx + 7 * scale, cy + 8 * scale, 18 * scale - stroke);
    gfx->drawCircle(cx - 9 * scale, cy + 12 * scale, 13 * scale - stroke);
  }
  gfx->drawBox(cx - 22 * scale, cy + 24 * scale, 43 * scale, scale);

  if (visual == WEATHER_RAIN) {
    for (int x = -13; x <= 13; x += 13) {
      gfx->drawLine(cx + x * scale, cy + 29 * scale, cx + (x - 4) * scale, cy + 36 * scale);
    }
  } else if (visual == WEATHER_THUNDER) {
    gfx->drawLine(cx + 2 * scale, cy + 27 * scale, cx - 5 * scale, cy + 38 * scale);
    gfx->drawLine(cx - 5 * scale, cy + 38 * scale, cx + 2 * scale, cy + 36 * scale);
    gfx->drawLine(cx + 2 * scale, cy + 36 * scale, cx - 3 * scale, cy + 45 * scale);
  }
}

void drawWeatherIcon(int cx, int cy) {
  if (warningState != NORMAL) {
    gfx->drawCircle(cx, cy, 27); gfx->drawCircle(cx, cy, 26);
    const char *label = warningState == RAIN_AMBER ? "黃雨" :
      warningState == RAIN_RED ? "紅雨" : warningState == RAIN_BLACK ? "黑雨" :
      warningState == TC1 ? "T1" : warningState == TC3 ? "T3" :
      warningState == TC8 ? "T8" : warningState == TC9 ? "T9" : "T10";
    gfx->setFont(u8g2_font_unifont_t_chinese3);
    centered(label, cx - 27, 54, cy + 5);
    return;
  }
  drawWeatherCondition(cx, cy, weatherVisual, 1);
}

void drawDashboard() {
  tm now = {}; getLocalTime(&now, 50);
  gfx->clearBuffer(); gfx->setDrawColor(1);
  gfx->drawFrame(0, 0, SCREEN_W, SCREEN_H);
  gfx->drawVLine(230, 0, 300); gfx->drawHLine(0, 40, 230);
  gfx->drawHLine(0, 126, 230); gfx->drawHLine(0, 212, 230);
  gfx->drawVLine(90, 40, 260); gfx->drawVLine(160, 40, 260);

  gfx->setFont(u8g2_font_7x14B_tf); gfx->drawStr(16, 27, "ROUTE");
  gfx->setFont(u8g2_font_helvB14_tf);
  centered("1st", 90, 70, 27); centered("2nd", 160, 70, 27);

  int rowTop[3] = {40, 126, 212};
  for (int r = 0; r < 3; ++r) {
    int y = rowTop[r];
    gfx->drawRBox(6, y + 17, 78, 52, 5); gfx->setDrawColor(0);
    gfx->setFont(u8g2_font_helvB18_tf); centered(routes[r].route, 6, 78, y + 51);
    gfx->setDrawColor(1);
    for (int i = 0; i < 2; ++i) {
      char etaText[6];
      if (routes[r].eta[i] < 0) strcpy(etaText, "--");
      else snprintf(etaText, sizeof(etaText), "%d", routes[r].eta[i]);
      gfx->setFont(u8g2_font_logisoso28_tn); centered(etaText, 90 + i * 70, 54, y + 55);
      if (routes[r].eta[i] >= 0) {
        gfx->setFont(u8g2_font_unifont_t_chinese3); gfx->drawUTF8(143 + i * 70, y + 55, "分");
      }
    }
  }

  uint8_t battery = Adc_GetBatteryLevel();
  gfx->drawFrame(331, 12, 26, 12); gfx->drawBox(357, 15, 3, 6);
  gfx->drawBox(334, 15, map(battery, 0, 100, 0, 20), 6);
  char text[28]; gfx->setFont(u8g2_font_7x14B_tf);
  snprintf(text, sizeof(text), "%u%%", battery); gfx->drawStr(365, 23, text);

  gfx->setFont(u8g2_font_logisoso24_tn);
  snprintf(text, sizeof(text), "%02d/%02d", now.tm_mday, now.tm_mon + 1); centered(text, 230, 170, 66);
  static const char *week[] = {"星期日","星期一","星期二","星期三","星期四","星期五","星期六"};
  gfx->drawRBox(283, 76, 64, 26, 4); gfx->setDrawColor(0);
  gfx->setFont(u8g2_font_unifont_t_chinese3); centered(week[now.tm_wday], 283, 64, 95);
  gfx->setDrawColor(1); gfx->setFont(u8g2_font_logisoso38_tn);
  snprintf(text, sizeof(text), "%02d:%02d", now.tm_hour, now.tm_min); centered(text, 230, 170, 148);
  gfx->drawHLine(240, 151, 150);

  drawWeatherIcon(270, 217);
  gfx->setFont(u8g2_font_unifont_t_chinese3);
  gfx->drawUTF8(307, 178, "上水");
  char number[10];
  gfx->setFont(u8g2_font_helvB18_tf);
  if (isnan(localTemp)) strcpy(number, "--");
  else if (strcmp(weatherSource, "OPEN-METEO") == 0)
    snprintf(number, sizeof(number), "%.1f", localTemp);
  else
    snprintf(number, sizeof(number), "%.0f", localTemp);
  drawBoldStr(307, 205, number);
  int unitX = 309 + gfx->getStrWidth(number);
  gfx->setFont(u8g2_font_7x14_tf);
  gfx->drawStr(unitX, 205, "C");

  gfx->setFont(u8g2_font_7x14_tf);
  gfx->drawStr(307, 232, "RH");
  gfx->setFont(u8g2_font_helvB12_tf);
  if (isnan(localHumidity)) strcpy(number, "--");
  else snprintf(number, sizeof(number), "%.0f", localHumidity);
  drawBoldStr(329, 232, number);
  unitX = 331 + gfx->getStrWidth(number);
  gfx->setFont(u8g2_font_7x14_tf);
  gfx->drawStr(unitX, 232, "%");

  gfx->setFont(u8g2_font_5x7_tf);
  const bool staleWarning = warningStale || WiFi.status() != WL_CONNECTED;
  gfx->drawStr(307, 256, warningState == NORMAL ? weatherSource :
               staleWarning ? "STALE WARNING" : "WARNING");
  if (!strlen(WIFI_SSID)) { gfx->setFont(u8g2_font_5x7_tf); gfx->drawStr(240, 292, "EDIT config.h"); }
  gfx->sendBuffer();
}

void drawSleepScreen(const tm &now) {
  gfx->clearBuffer();
  gfx->setDrawColor(1);
  gfx->drawFrame(0, 0, SCREEN_W, SCREEN_H);

  uint8_t battery = Adc_GetBatteryLevel();
  gfx->drawFrame(331, 12, 26, 12);
  gfx->drawBox(357, 15, 3, 6);
  gfx->drawBox(334, 15, map(battery, 0, 100, 0, 20), 6);
  char text[24];
  gfx->setFont(u8g2_font_7x14B_tf);
  snprintf(text, sizeof(text), "%u%%", battery);
  gfx->drawStr(392 - gfx->getStrWidth(text), 23, text);

  const DailyForecast *forecast = standbyForecast(forecastDateKey(now));
  if (forecast) {
    drawWeatherCondition(103, 119, forecast->visual, 2);

    char low[5], high[5];
    snprintf(low, sizeof(low), "%d", (int)forecast->minimum);
    snprintf(high, sizeof(high), "%d", (int)forecast->maximum);
    gfx->setFont(u8g2_font_logisoso38_tn);
    const int lowWidth = gfx->getStrWidth(low), highWidth = gfx->getStrWidth(high);
    constexpr int degreeWidth = 12, dashWidth = 24;
    const int rangeWidth = lowWidth + highWidth + 2 * degreeWidth + dashWidth;
    int x = 168 + (200 - rangeWidth) / 2;
    gfx->drawStr(x, 148, low);
    x += lowWidth;
    // Draw the degree symbols and en dash so the numeric font needs no extra glyphs.
    gfx->drawCircle(x + 4, 116, 3);
    gfx->drawBox(x + degreeWidth + 3, 129, dashWidth - 6, 3);
    x += degreeWidth + dashWidth;
    gfx->drawStr(x, 148, high);
    gfx->drawCircle(x + highWidth + 4, 116, 3);

    snprintf(text, sizeof(text), "%02u/%02u",
             (unsigned)(forecast->date % 100), (unsigned)((forecast->date / 100) % 100));
    gfx->setFont(u8g2_font_helvB14_tf);
    centered(text, 168, 200, 178);
  }

  const int sleepY = forecast ? 241 : 149;
  gfx->drawDisc(175, sleepY, 11);
  gfx->setDrawColor(0);
  gfx->drawDisc(181, sleepY - 6, 11);
  gfx->setDrawColor(1);
  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->drawStr(194, sleepY + 6, "Zzz");
  gfx->sendBuffer();
}

void drawTestStage(const char *title, const char *detail) {
  gfx->clearBuffer();
  gfx->setDrawColor(1);
  gfx->drawFrame(0, 0, SCREEN_W, SCREEN_H);
  gfx->setFont(u8g2_font_helvB24_tf);
  centered(title, 40, 360, 125);
  gfx->setFont(u8g2_font_helvB14_tf);
  centered(detail, 40, 360, 180);
  gfx->sendBuffer();
}

void enterScheduledStandby(const tm &now) {
  const uint16_t wakeMinute = nextWakeMinute(now);
  const bool quickTest = ENABLE_LIGHT_SLEEP_QUICK_TEST &&
                         !lightSleepQuickTestComplete;
#if ENABLE_SCHEDULED_LIGHT_SLEEP
  static uint32_t lastSleepReturn = 0;
  static uint32_t retryDelay = 0;
#endif
  if (!standbyMode) {
    Serial.printf("Standby at %02d:%02d:%02d; resume at %02u:%02u\n",
                  now.tm_hour, now.tm_min, now.tm_sec,
                  wakeMinute / 60, wakeMinute % 60);
    drawSleepScreen(now);
#if ENABLE_RLCD_LOW_POWER_MODE && ENABLE_SCHEDULED_LIGHT_SLEEP && !DEBUG_FORCE_ACTIVE
    if (!quickTest) {
      display.sendF("c", 0x39);
      delay(100);
    }
#endif
    putShtc3ToSleep();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    standbyMode = true;
#if ENABLE_SCHEDULED_LIGHT_SLEEP
    retryDelay = 0;
#endif
  }

#if ENABLE_SCHEDULED_LIGHT_SLEEP
  if (retryDelay && millis() - lastSleepReturn < retryDelay) {
    delay(1000);
    return;
  }
  const uint32_t sleepSeconds = quickTest
      ? (uint32_t)LIGHT_SLEEP_QUICK_TEST_SECONDS
      : secondsUntilWake(now, wakeMinute);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  const esp_err_t timerResult =
      esp_sleep_enable_timer_wakeup((uint64_t)sleepSeconds * 1000000ULL);
  Serial.printf("Light Sleep timer: %lu seconds; setup=%s (%d)\n",
                (unsigned long)sleepSeconds,
                esp_err_to_name(timerResult), timerResult);
  Serial.flush();

  esp_err_t sleepResult = timerResult;
  if (timerResult == ESP_OK) {
    delay(100);
    sleepResult = esp_light_sleep_start();
  }

  const esp_sleep_wakeup_cause_t wakeCause = esp_sleep_get_wakeup_cause();
  Serial.printf("Light Sleep returned: %s (%d); wake cause=%d\n",
                esp_err_to_name(sleepResult), sleepResult, wakeCause);
  Serial.flush();

  tm resumedTime = {};
  const bool timeValid = getLocalTime(&resumedTime, 100) ||
                         recoverStandbyClock(resumedTime);
  const bool timerWake = sleepResult == ESP_OK &&
                         wakeCause == ESP_SLEEP_WAKEUP_TIMER;

  if (quickTest) {
    lightSleepQuickTestComplete = true;
    standbyMode = false;
    lastDrawnMinute = -1;
    lastDataRefresh = 0;
    lastWarningRefresh = 0;
    currentWeatherAttempts = WEATHER_ATTEMPTS;

    drawTestStage(timerWake ? "WAKE PASS" : "WAKE FAIL",
                  "Stage 1: timer returned");
    delay(8000);

    const bool wifiPassed = connectWifi();
    drawTestStage(wifiPassed ? "WIFI PASS" : "WIFI FAIL",
                  "Stage 2: connection test");
    delay(8000);

    if (wifiPassed) syncClock();
    if (getLocalTime(&resumedTime, 100)) applyRouteSchedule(resumedTime);
    Serial.println("Quick test complete; drawing dashboard and staying awake");
    refreshData();
    return;
  }

  if (timeValid && isActiveWindow(resumedTime)) {
    leaveScheduledStandby(resumedTime);
    return;
  }

  // Keep polling the window offline during backoff so a failed timer cannot delay resume.
  Serial.println(timerWake ? "Timer returned outside the active window" :
                            "Light Sleep failed or woke unexpectedly");
  lastSleepReturn = millis();
  retryDelay = retryDelay == 0 ? 1000 : 30000;
#else
  Serial.println("Scheduled Light Sleep disabled; remaining awake");
  leaveScheduledStandby(now);
#endif
}

bool connectWifi() {
  if (!strlen(WIFI_SSID)) {
    Serial.println("Wi-Fi not configured: edit config.h");
    return false;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(true);
  if (DEBUG_FORCE_ACTIVE) Serial.println("Connecting to Wi-Fi");
  else Serial.printf("Connecting to Wi-Fi: %s\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 20000) delay(250);
  if (WiFi.status() == WL_CONNECTED) {
    if (DEBUG_FORCE_ACTIVE) Serial.printf("Wi-Fi connected. RSSI=%d dBm\n", WiFi.RSSI());
    else Serial.printf("Wi-Fi connected. IP=%s RSSI=%d dBm\n",
                       WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
  }
  Serial.printf("Wi-Fi failed. status=%d\n", WiFi.status());
  return false;
}

void leaveScheduledStandby(const tm &wakeTime) {
  tm now = wakeTime;
#if ENABLE_RLCD_LOW_POWER_MODE && ENABLE_SCHEDULED_LIGHT_SLEEP && !DEBUG_FORCE_ACTIVE
  display.sendF("c", 0x38);
  delay(300);
  if (!getLocalTime(&now, 10) || !isActiveWindow(now)) {
    // The window closed during settling; keep the original frame and stay offline.
    display.sendF("c", 0x39);
    delay(100);
    return;
  }
#endif
#if ENABLE_STANDBY_CPU_SCALING
  if (!setCpuFrequencyMhz(ACTIVE_CPU_MHZ)) {
    Serial.printf("Cannot restore active CPU frequency to %d MHz\n",
                  ACTIVE_CPU_MHZ);
  }
#endif
  standbyMode = false;
  lastDrawnMinute = -1;
  lastDataRefresh = 0;
  lastWarningRefresh = 0;
  currentWeatherAttempts = WEATHER_ATTEMPTS;
  Serial.printf("Active window started at %02d:%02d:%02d\n",
                now.tm_hour, now.tm_min, now.tm_sec);
#if ENABLE_STANDBY_CPU_SCALING
  Serial.printf("Active CPU frequency: %u MHz\n", getCpuFrequencyMhz());
#endif
  connectWifi();
  syncClock();
  applyRouteSchedule(now);
  refreshData();
}

void syncClock() {
  configTime(8 * 3600, 0, "time.cloudflare.com", "pool.ntp.org", "time.google.com");
  tm v = {};
  if (getLocalTime(&v, 8000)) { writeRtc(v); return; }
  if (readRtc(v)) {
    time_t utc = hongKongTimeToUtc(v);
    timeval tv = {utc, 0}; settimeofday(&tv, nullptr);
  }
}

bool canRefreshWeather(tm &now) {
  return WiFi.status() == WL_CONNECTED && getLocalTime(&now, 10) &&
         (DEBUG_FORCE_ACTIVE || !ENABLE_SCHEDULED_LIGHT_SLEEP || lightSleepQuickTestComplete || isActiveWindow(now));
}

void refreshData(bool deferForecast) {
  if (WiFi.status() == WL_CONNECTED) {
    for (RouteData &route : routes) fetchRoute(route);
    tm now = {};
    if (currentWeatherAttempts && canRefreshWeather(now)) {
      --currentWeatherAttempts;
      if (fetchOutdoorWeather()) {
        currentWeatherAttempts = 0;
      } else if (canRefreshWeather(now)) {
        Serial.println("HKO unavailable; trying Open-Meteo fallback");
        if (fetchOpenMeteoWeather()) currentWeatherAttempts = 0;
        else weatherSource = "NO DATA";
      }
    }
    if ((lastWarningRefresh == 0 || millis() - lastWarningRefresh >= WARNING_REFRESH_MS) &&
        canRefreshWeather(now)) {
      fetchWarnings();
      lastWarningRefresh = millis();
    }
    if (!deferForecast && canRefreshWeather(now)) {
      const uint32_t date = forecastDateKey(now);
      if (date != forecastRequestDate) {
        forecastRequestDate = date;
        forecastAttempts = WEATHER_ATTEMPTS;
      }
      if (forecastAttempts) {
        --forecastAttempts;
        if (fetchDailyForecast(now, false)) forecastAttempts = 0;
      }
    }
  } else {
    warningStale = true;
  }
  lastDataRefresh = millis(); drawDashboard();
}

void setup() {
  // GPIO holds survive a deep-sleep reset; release them before SPI init.
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(DISPLAY_SCK_PIN);
  gpio_hold_dis(DISPLAY_MOSI_PIN);
  gpio_hold_dis(DISPLAY_DC_PIN);
  gpio_hold_dis(DISPLAY_CS_PIN);
  gpio_hold_dis(DISPLAY_RST_PIN);
  Serial.begin(115200);
  if (DEBUG_FORCE_ACTIVE) Serial.printf("[debug] Forced active; reset=%d (power-on=%d)\n",
                                       (int)esp_reset_reason(), (int)(esp_reset_reason() == ESP_RST_POWERON));
  Wire.begin(14, 13); Adc_PortInit();
  putShtc3ToSleep();
  SPI.begin(DISPLAY_SCK_PIN, -1, DISPLAY_MOSI_PIN, DISPLAY_CS_PIN);
  display.begin();
  display.setBusClock(24000000);

  // Seed the ESP32 clock from the board RTC before checking active windows.
  tm rtcTime = {};
  const bool rtcValid = readRtc(rtcTime);
  if (DEBUG_FORCE_ACTIVE) Serial.printf("[debug] RTC valid=%d\n", (int)rtcValid);
  if (rtcValid) {
    time_t utc = hongKongTimeToUtc(rtcTime);
    timeval tv = {utc, 0};
    settimeofday(&tv, nullptr);
  }

  connectWifi();
  syncClock();
  tm initialTime = {};
  bool timeValid = getLocalTime(&initialTime, 100);
  if (DEBUG_FORCE_ACTIVE) {
    Serial.printf("[debug] HK time valid=%d; HK date=%lu; scheduled active=%d; Wi-Fi status=%d\n",
                  (int)timeValid, timeValid ? (unsigned long)forecastDateKey(initialTime) : 0UL,
                  (int)(timeValid && isActiveWindow(initialTime)), (int)WiFi.status());
    if (WiFi.status() != WL_CONNECTED || !timeValid)
      Serial.println("[forecast] Not fetched at boot: Wi-Fi or HK clock unavailable");
  }
  bool startupForecastAttempted = false;
  if (!DEBUG_FORCE_ACTIVE && ENABLE_SCHEDULED_LIGHT_SLEEP && !ENABLE_LIGHT_SLEEP_QUICK_TEST &&
      esp_reset_reason() == ESP_RST_POWERON && WiFi.status() == WL_CONNECTED && timeValid &&
      !isActiveWindow(initialTime) && !standbyForecast(forecastDateKey(initialTime))) {
    startupForecastAttempted = true;
    const uint32_t date = forecastDateKey(initialTime);
    if (fetchDailyForecast(initialTime, true)) {
      forecastRequestDate = date;
      forecastAttempts = 0;
    }
    timeValid = getLocalTime(&initialTime, 100);
  }
  if (timeValid) {
    applyRouteSchedule(initialTime);
    if (!DEBUG_FORCE_ACTIVE && (ENABLE_LIGHT_SLEEP_QUICK_TEST || !isActiveWindow(initialTime))) {
      if (ENABLE_LIGHT_SLEEP_QUICK_TEST) {
        drawTestStage("REMOVE USB",
                      "35E battery test starts in 20 sec");
        Serial.println("Remove USB now; 35E battery test starts in 20 seconds");
        Serial.flush();
        delay((uint32_t)LIGHT_SLEEP_TEST_UNPLUG_DELAY_SECONDS * 1000UL);
      }
      enterScheduledStandby(initialTime);
      return;
    }
  } else {
    Serial.println("Clock unavailable; staying awake");
  }
  refreshData(startupForecastAttempted);
}

void loop() {
  tm now = {};

  if (!getLocalTime(&now, 10) && !(standbyMode && recoverStandbyClock(now))) {
    delay(1000);
    return;
  }

#if ENABLE_SCHEDULED_LIGHT_SLEEP && !DEBUG_FORCE_ACTIVE
  if (!lightSleepQuickTestComplete && !isActiveWindow(now)) {
    enterScheduledStandby(now);
    return;
  }
  if (standbyMode) {
    leaveScheduledStandby(now);
    return;
  }
#endif

  if (now.tm_min != lastDrawnMinute) {
    lastDrawnMinute = now.tm_min;
    if (applyRouteSchedule(now)) refreshData();
    else drawDashboard();
  }
  if (millis() - lastDataRefresh >= DATA_REFRESH_MS) refreshData();
  delay(250);
}

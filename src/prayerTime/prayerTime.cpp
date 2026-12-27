#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <flashUtils/flashUtils.h>
#include <weather/weather.h>
#include <settings/settings.h>
#include <shared/network_turn.h>
#include <rtcClock/rtcClock.h>
#include <rtcClock/clockSync.h>
#include "azanSchedule.h"
#include "prayerTime.h"

const char *const PRAYER_NAMES[PRAYER_COUNT] = {"Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"};
bool AzanNow = false;

namespace
{
  // After a failed download: try again soon for a while, then less often (a longer outage)
  const unsigned long RETRY_SOON_MS = 30000;
  const unsigned long RETRY_LATER_MS = 300000;
  const int SOON_RETRIES = 10;

  PrayerTimes current; // written only by the prayer task, under the lock
  SemaphoreHandle_t currentLock = xSemaphoreCreateMutex();
  volatile bool refreshRequested = false;

  // Decides when to download something: once per period (an hour, a day), and again later if it failed.
  class Download
  {
  public:
    bool due(uint32_t period) const
    {
      if (done_ && period == period_)
        return false;
      return failures_ == 0 || millis() - lastTry_ >= (failures_ <= SOON_RETRIES ? RETRY_SOON_MS : RETRY_LATER_MS);
    }
    void finished(bool success, uint32_t period)
    {
      lastTry_ = millis();
      if (!success)
      {
        failures_++;
      }
      else
      {
        failures_ = 0;
        done_ = true;
        period_ = period;
      }
    }

  private:
    bool done_ = false;
    int failures_ = 0; // in a row
    uint32_t period_ = 0;
    unsigned long lastTry_ = 0;
  };

  void setPrayerTimes(const PrayerTimes &times)
  {
    xSemaphoreTake(currentLock, portMAX_DELAY);
    current = times;
    xSemaphoreGive(currentLock);
  }

  bool fetchPrayerTimes(const DateTime &day)
  {
    const Settings cfg = settings::get();
    char url[160];
    snprintf(url, sizeof(url), "https://api.aladhan.com/v1/timings/%02d-%02d-%d?latitude=%.4f&longitude=%.4f&method=%d",
             day.day(), day.month(), day.year(), cfg.latitude, cfg.longitude, cfg.prayerMethod);

    String payload;
    {
      NetworkTurn turn;
      WiFiClientSecure secure; // the API no longer answers without encryption
      secure.setInsecure();
      secure.setHandshakeTimeout(10); // seconds
      HTTPClient http;
      http.begin(secure, url);
      http.setConnectTimeout(5000);
      http.setTimeout(5000);
      const int code = http.GET();
      Serial.printf("Prayer HTTP Code: %d, free heap %u\n", code, (unsigned)ESP.getFreeHeap());
      if (code == HTTP_CODE_OK) // error replies have a body too
        payload = http.getString();
      http.end();
    }
    if (payload.length() == 0)
      return false;

    StaticJsonDocument<256> filter; // keep only the five times
    for (const char *name : PRAYER_NAMES)
      filter["data"]["timings"][name] = true;
    DynamicJsonDocument doc(1024);
    const DeserializationError error = deserializeJson(doc, payload, DeserializationOption::Filter(filter));
    if (error)
    {
      Serial.printf("Prayer reply not understood: %s\n", error.c_str());
      return false;
    }

    PrayerTimes times;
    for (int i = 0; i < PRAYER_COUNT; i++)
      times.at[i] = doc["data"]["timings"][PRAYER_NAMES[i]] | "";
    if (!prayerTimesValid(times.at, PRAYER_COUNT))
    {
      Serial.println("Prayer reply has no valid times, keeping the saved ones.");
      return false;
    }
    setPrayerTimes(times);
    storeStringArray("prayTimeArray", times.at, PRAYER_COUNT);
    Serial.println("Prayer times updated.");
    return true;
  }
}

PrayerTimes prayerTimes()
{
  xSemaphoreTake(currentLock, portMAX_DELAY);
  PrayerTimes copy = current;
  xSemaphoreGive(currentLock);
  return copy;
}

void requestPrayerRefresh() { refreshRequested = true; }

// Triggers the azan, and keeps the clock, the weather and the prayer times up to date.
void isPrayTime(void *parameter)
{
  // The times saved last time, so the azan also works before (or without) an internet connection
  PrayerTimes saved;
  loadStringArray("prayTimeArray", saved.at, PRAYER_COUNT);
  setPrayerTimes(saved);

  AzanSchedule schedule;
  Download weather, prayers;

  for (;;)
  {
    clockSyncUpdate();
    const uint32_t minuteNow = rtcNow().unixtime() / 60;

    // Before the downloads below, which can take many seconds. Ask even when the azan is off, so that
    // turning it on does not play one that has just passed.
    if (schedule.due(minuteNow, current.at, PRAYER_COUNT) && settings::get().prayerEnabled)
      AzanNow = true;

    if (refreshRequested)
    {
      refreshRequested = false; // before the downloads: a change made during them asks again
      weather = Download();
      prayers = Download();
    }

    if (WiFi.status() == WL_CONNECTED)
    {
      // One download per pass. The weather goes first: it brings the time zone, which the clock needs
      // to know today's date.
      const uint32_t hour = minuteNow / 60;
      const uint32_t day = hour / 24;
      if (weather.due(hour))
        weather.finished(fetchWeather(), hour);
      else if (prayers.due(day))
        prayers.finished(fetchPrayerTimes(rtcNow()), day);
    }

    vTaskDelay(500 / portTICK_PERIOD_MS);
  }
}

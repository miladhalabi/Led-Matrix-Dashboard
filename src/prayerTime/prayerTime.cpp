#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time/time.h>
#include <flashUtils/flashUtils.h>
#include <weather/weather.h>
#include <settings/settings.h>
#include <rtcClock/rtcClock.h>
#include "azanSchedule.h"

const int prayTimeArrayLen = 5;
String prayTimeArray[prayTimeArrayLen];
bool AzanNow = false;
bool fetchingAPI = false;

bool prayerTimeFetch(int year, int month, int day)
{
  bool success = false;
  fetchingAPI = true;
  vTaskDelay(10 / portTICK_PERIOD_MS);
  // Use http instead of https to save RAM (SSL overhead)
  String serverName = "http://api.aladhan.com/v1/timingsByCity/" + String(day) + "-" + String(month) + "-" + String(year) + "?city=Damascus&country=Syria&method=8";

  if (WiFi.status() == WL_CONNECTED)
  {
    HTTPClient http;
    http.begin(serverName.c_str());
    http.setConnectTimeout(5000);
    http.setTimeout(5000);

    // Perform the HTTP GET request
    int httpResponseCode = http.GET();
    
    Serial.print("Prayer HTTP Code: ");
    Serial.println(httpResponseCode);
    Serial.print("Free Heap before parse: ");
    Serial.println(ESP.getFreeHeap());

    // Error replies have a body too, so only a 200 may replace the saved times
    if (httpResponseCode == HTTP_CODE_OK)
    {
      String payload = http.getString();
      Serial.println("Prayer Payload: " + payload);
      
      DynamicJsonDocument doc(4096);
      DeserializationError error = deserializeJson(doc, payload);
      
      if (!error) {
        // Fajr, Dhuhr, Asr, Maghrib, Isha. A missing one reads as "null", which is not valid.
        JsonVariant timings = doc["data"]["timings"];
        const String times[prayTimeArrayLen] = {timings["Fajr"], timings["Dhuhr"], timings["Asr"], timings["Maghrib"], timings["Isha"]};

        if (prayerTimesValid(times, prayTimeArrayLen)) {
          for (int i = 0; i < prayTimeArrayLen; i++)
            prayTimeArray[i] = times[i];
          storeStringArray("prayTimeArray", prayTimeArray, prayTimeArrayLen);

          Serial.println("Prayer times fetched successfully.");
          success = true;
        } else {
          Serial.println("Prayer reply has no valid times, keeping the saved ones.");
        }
      } else {
        Serial.print("Prayer deserializeJson() failed: ");
        Serial.println(error.c_str());
      }
    }
    else
    {
      Serial.print("Error code: ");
      Serial.println(httpResponseCode);
    }
    
    // End the HTTP connection
    http.end();
  }
  else
  {
    Serial.println("WiFi Disconnected");
  }

  fetchingAPI = false;
  return success;
}

namespace
{
  const unsigned long FIRST_FETCH_RETRY_MS = 30000; // nothing fetched since boot
  const unsigned long FETCH_RETRY_MS = 300000;
}

// Triggers the azan, and refreshes the prayer times and the weather once an hour.
void isPrayTime(void *parameter)
{
  // The times saved last time, so the azan also works before (or without) an internet connection
  loadStringArray("prayTimeArray", prayTimeArray, prayTimeArrayLen);

  AzanSchedule schedule;
  bool fetched = false;
  uint32_t fetchedHour = 0;
  bool tried = false;
  unsigned long lastTry = 0;

  for (;;)
  {
    const uint32_t minuteNow = rtcNow().unixtime() / 60;

    // Before the download below, which can take many seconds. Ask even when the azan is off, so that
    // turning it on does not play one that has just passed.
    if (schedule.due(minuteNow, prayTimeArray, prayTimeArrayLen) && settings::get().prayerEnabled)
      AzanNow = true;

    const uint32_t hourNow = minuteNow / 60;
    const bool fetchDue = !fetched || hourNow != fetchedHour;
    const bool mayTry = !tried || millis() - lastTry >= (fetched ? FETCH_RETRY_MS : FIRST_FETCH_RETRY_MS);
    if (fetchDue && mayTry && WiFi.status() == WL_CONNECTED)
    {
      const DateTime today = rtcNow();
      const bool pSuccess = prayerTimeFetch(today.year(), today.month(), today.day());
      const bool wSuccess = fetchWeather();
      tried = true;
      lastTry = millis();
      if (pSuccess && wSuccess)
      {
        fetched = true;
        fetchedHour = hourNow;
      }
      else
      {
        Serial.println("Internet fetch failed, will retry.");
      }
    }

    vTaskDelay(500 / portTICK_PERIOD_MS);
  }
}

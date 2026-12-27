#include <Arduino.h>
#include <esp_task_wdt.h>
#include <time.h>
#include <RTClib.h>
#include <rtcClock/rtcClock.h>
#include <Wire.h>
#include "DFRobotDFPlayerMini.h"
#include <formaters/formaters.h>
#include <utils/utils.h>
#include <display/display.h>
#include <encoder/encoder.h>
#include <telegram/telegram.h>
#include <prayerTime/prayerTime.h>
#include <weather/weather.h>
#include <settings/settings.h>

#define PRESS_PIN 32

DFRobotDFPlayerMini player;

SharedString timeNow;
SharedString dateNow;
bool AlarmExit = false;

void handleTimeTask(void *parameter)
{
  for (;;)
  {
    DateTime now = rtcNow();
    const Settings cfg = settings::get();
    bool isPM;
    String timeString = formatTime12Hour(now.hour(), now.minute(), isPM);
    String displayString = timeString + (isPM ? "." : "");

    String dateStr = String(now.year()) + "/" + String(now.month()) + "/" + String(now.day());
    String fullDate = dateStr + "  " + weatherTemp.get() + " " + weatherGlyph.get();

    // icons for "alarm is on" (\x01) and "azan is on" (\x02)
    String icons = "";
    if (cfg.alarmEnabled)
      icons += " \x01";
    if (cfg.prayerEnabled)
      icons += " \x02";
    dateNow.set(fullDate + icons);
    timeNow.set(displayString);
    esp_task_wdt_reset();                  // Reset the watchdog timer
    vTaskDelay(1000 / portTICK_PERIOD_MS); // Update every 1 second
  }
}

namespace
{
  const unsigned long ALARM_SCREEN_MS = 180000; // the alarm gives up after three minutes
  const unsigned long ALARM_CHECK_MS = 250;
  bool alarmShowing = false;
  unsigned long alarmShownAt = 0;
  unsigned long lastAlarmCheck = 0;

  // The alarm screen and the sound belong to two tasks, and both must notice a stop. So this counts the
  // requests, and each task compares it with the number it has seen.
  volatile uint32_t stopRequests = 0;
  volatile bool soundOn = false;

  bool stopRequested(uint32_t &seen)
  {
    const uint32_t now = stopRequests;
    const bool requested = now != seen;
    seen = now;
    return requested;
  }
}

void stopRinging() { stopRequests = stopRequests + 1; }
bool isRinging() { return soundOn; }

// True when the alarm should start now. The local menu asks too, so it can make way for the alarm.
bool alarmDue()
{
  if (millis() - lastAlarmCheck < ALARM_CHECK_MS)
    return false;
  lastAlarmCheck = millis();

  const DateTime now = rtcNow();
  const Settings cfg = settings::get();
  if (now.minute() != cfg.alarmMinute)
  {
    AlarmExit = false;
    return false;
  }
  return now.hour() == cfg.alarmHour && cfg.alarmEnabled && !AlarmExit;
}

// Called from the display task on every pass. Never blocks.
// While it returns true the display shows "ALARM" and the caller must leave the matrix alone.
bool HandleAlarmTask()
{
  static uint32_t seenStops = 0;
  const bool stop = stopRequested(seenStops);
  if (alarmShowing)
  {
    if (millis() - alarmShownAt > ALARM_SCREEN_MS || stop || longpress(PRESS_PIN, 20, 0))
    {
      Serial.println("alarm goes");
      AlarmExit = true;
      alarmShowing = false;
    }
    return alarmShowing;
  }

  if (alarmDue())
  {
    ringSent = true;
    myDisplay.print("ALARM");
    alarmShowing = true;
    alarmShownAt = millis();
    return true;
  }
  return false;
}

// Plays the alarm / azan sound and stops it on a button press or after a timeout.
void alarmRing(void *parameter)
{
  unsigned long oldRingTime = 0;
  unsigned long oldAzanTime = 0;
  bool ringed = false;
  bool Azan = false;
  uint32_t seenStops = 0;
  for (;;)
  {
    const bool stop = stopRequested(seenStops);
    if (ringSent == true)
    {
      oldRingTime = millis();
      player.loop(settings::get().music);
      ringSent = false;
      ringed = true;
    }
    else if (AzanNow == true)
    {
      Serial.println("AZAN");
      oldAzanTime = millis();
      player.play(5);
      AzanNow = false;
      Azan = true;
    }

    if ((stop && (ringed || Azan)) || (longpress(PRESS_PIN, 20, 0) && ringed == true) || (longpress(PRESS_PIN, 20, 0) && Azan == true) || ((millis() - oldRingTime > 180000) && ringed == true) || ((millis() - oldAzanTime > 234000) && Azan == true))
    {
      player.stop(); // there is one player, so this ends both
      ringed = false;
      Azan = false;
    }
    soundOn = ringed || Azan;
    vTaskDelay(20 / portTICK_PERIOD_MS); // without this the task spins and starves the others
  }
}

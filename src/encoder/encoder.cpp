#include <Arduino.h>
#include <ESP32Encoder.h>
#include <time/time.h>
#include <RTClib.h>
#include <Wire.h>
#include <esp_task_wdt.h>
#include <display/display.h>
#include <display/screenCopy.h>
#include <utils/utils.h>
#include <flashUtils/flashUtils.h>
#include <converters/converters.h>
#include <settings/settings.h>
#include "knob.h"
#define PRESS_PIN 32

ESP32Encoder encoder;

static const unsigned long MENU_IDLE_MS = 60000; // the menu closes by itself after a minute without input
static const long REDRAW = -999;                 // a knob position that never matches, to force a redraw

void handleEncoder()
{
  enum State
  {
    MAIN_MENU,
    SET_TIME,
    SET_ALARM,
    SET_BRIGHTNESS,
    SET_ALARM_STATUS,
    SET_ALARM_VOL,
    SET_MUSIC,
    SET_PRAY_STATE,
  };

  State currentState = MAIN_MENU;
  int menuOption = 0;
  int pressCounter = 0;

  // Values being edited. They are loaded when an item is opened and saved only when the user confirms.
  Settings draft = settings::get();
  int hours = 12, minutes = 0, day = 1, month = 1, year = 0;
  bool pm = false;

  int previewedMusic = -1;
  long oldPosition = REDRAW;
  long lastTurnPosition = 0;
  unsigned long lastInput = millis();

  auto openItem = [&](State state, const char *title)
  {
    currentState = state;
    draft = settings::get();
    myDisplay.print(title);
    delay(1000);
  };
  auto closeItem = [&]()
  {
    myDisplay.print("EXIT");
    delay(1000);
    encoder.clearCount();
    currentState = MAIN_MENU;
    pressCounter = 0;
    oldPosition = REDRAW;
  };

  myDisplay.print("Menu");
  delay(1000);
  for (;;)
  {
    updateScreenCopy();
    // Make way for the alarm (the display task starts it), and do not stay open forever
    if (alarmDue() || millis() - lastInput > MENU_IDLE_MS)
    {
      if (currentState == SET_MUSIC)
        player.stop();
      applyBrightness(true); // undo an unsaved preview
      return;
    }

    long newPosition = encoder.getCount();
    if (longpress(PRESS_PIN, 1000, 0))
    {
      encoder.clearCount();
      pressCounter++;
      newPosition = 0;
      oldPosition = REDRAW;
      lastTurnPosition = 0;
      if (currentState == MAIN_MENU)
      {
        switch (menuOption)
        {
        case 0:
        {
          const DateTime now = rtcNow();
          convertTo12Hour(now.hour(), hours, pm);
          minutes = now.minute();
          day = now.day();
          month = now.month();
          year = now.year() - 2000;
          openItem(SET_TIME, "T.set");
          break;
        }
        case 1:
          openItem(SET_ALARM, "A.set");
          convertTo12Hour(draft.alarmHour, hours, pm);
          minutes = draft.alarmMinute;
          break;
        case 2:
          openItem(SET_BRIGHTNESS, "B.set");
          break;
        case 3:
          openItem(SET_ALARM_STATUS, "A.st");
          break;
        case 4:
          openItem(SET_ALARM_VOL, "V.st");
          break;
        case 5:
          openItem(SET_MUSIC, "M.st");
          previewedMusic = -1;
          break;
        case 6:
          openItem(SET_PRAY_STATE, "P.st");
          break;
        case 7:
          myDisplay.print("EXIT");
          delay(1000);
          applyBrightness(true);
          return; // Exit the function
        }
      }
    }

    if (newPosition != oldPosition)
    {
      oldPosition = newPosition;
      lastInput = millis();
      const int turns = newPosition - lastTurnPosition; // 0 when a value is shown for the first time
      lastTurnPosition = newPosition;

      if (currentState == MAIN_MENU)
      {
        static const char *const NAMES[] = {"Time", "Alarm", "Bright", "AlStat", "Volume", "Music", "PrStat", "Exit"};
        menuOption = constrain(newPosition, 0, 7);
        myDisplay.print(NAMES[menuOption]);
      }
      else if (currentState == SET_TIME)
      {
        if (pressCounter == 1)
        {
          hours = turnNumber(hours, turns, 1, 12);
          myDisplay.print("Hr>" + longToString(hours));
        }
        else if (pressCounter == 2)
        {
          pm = turnSwitch(pm, turns);
          myDisplay.print(pm ? ">PM" : ">AM");
        }
        else if (pressCounter == 3)
        {
          minutes = turnNumber(minutes, turns, 0, 59);
          myDisplay.print("Min>" + longToString(minutes));
        }
        else if (pressCounter == 4)
        {
          day = turnNumber(day, turns, 1, 31);
          myDisplay.print("Day>" + longToString(day));
        }
        else if (pressCounter == 5)
        {
          month = turnNumber(month, turns, 1, 12);
          myDisplay.print("Mon>" + longToString(month));
        }
        else if (pressCounter == 6)
        {
          year = turnNumber(year, turns, 1, 99);
          myDisplay.print(">" + longToString(2000 + year));
        }
        else if (pressCounter == 7)
        {
          int hour24, minute24;
          convertTo24Hour(hours, minutes, pm ? "PM" : "AM", hour24, minute24);
          rtcAdjust(DateTime(2000 + year, month, day, hour24, minute24, 0));
          closeItem();
        }
      }
      else if (currentState == SET_ALARM)
      {
        if (pressCounter == 1)
        {
          hours = turnNumber(hours, turns, 1, 12);
          myDisplay.print("Hr>" + longToString(hours));
        }
        else if (pressCounter == 2)
        {
          pm = turnSwitch(pm, turns);
          myDisplay.print(pm ? ">PM" : ">AM");
        }
        else if (pressCounter == 3)
        {
          minutes = turnNumber(minutes, turns, 0, 59);
          myDisplay.print("Min>" + longToString(minutes));
        }
        else if (pressCounter == 4)
        {
          int hour24, minute24;
          convertTo24Hour(hours, minutes, pm ? "PM" : "AM", hour24, minute24);
          settings::setAlarmTime(hour24, minute24);
          closeItem();
        }
      }
      else if (currentState == SET_BRIGHTNESS)
      {
        if (pressCounter == 1)
        {
          draft.brightness = turnNumber(draft.brightness, turns, 1, 8);
          myDisplay.setIntensity(draft.brightness);
          myDisplay.print("Bri>" + longToString(draft.brightness));
        }
        else if (pressCounter == 2)
        {
          settings::setBrightness(draft.brightness);
          closeItem();
        }
      }
      else if (currentState == SET_ALARM_STATUS)
      {
        if (pressCounter == 1)
        {
          draft.alarmEnabled = turnSwitch(draft.alarmEnabled, turns);
          myDisplay.print(draft.alarmEnabled ? "ON" : "OFF");
        }
        else if (pressCounter == 2)
        {
          settings::setAlarmEnabled(draft.alarmEnabled);
          closeItem();
        }
      }
      else if (currentState == SET_ALARM_VOL)
      {
        if (pressCounter == 1)
        {
          draft.volume = turnNumber(draft.volume, turns, 0, 30);
          myDisplay.print("Vol>" + longToString(draft.volume));
        }
        else if (pressCounter == 2)
        {
          settings::setVolume(draft.volume);
          delay(100);
          player.volume(draft.volume);
          closeItem();
        }
      }
      else if (currentState == SET_MUSIC)
      {
        if (pressCounter == 1)
        {
          draft.music = turnNumber(draft.music, turns, 0, 30);
          myDisplay.print(">" + longToString(draft.music));
          if (draft.music != previewedMusic)
          {
            delay(50);
            player.stop();
            delay(100);
            player.play(draft.music);
            delay(50);
            previewedMusic = draft.music;
          }
        }
        else if (pressCounter == 2)
        {
          player.stop();
          settings::setMusic(draft.music);
          closeItem();
        }
      }
      else if (currentState == SET_PRAY_STATE)
      {
        if (pressCounter == 1)
        {
          draft.prayerEnabled = turnSwitch(draft.prayerEnabled, turns);
          myDisplay.print(draft.prayerEnabled ? "ON" : "OFF");
        }
        else if (pressCounter == 2)
        {
          settings::setPrayerEnabled(draft.prayerEnabled);
          closeItem();
        }
      }
    }
    esp_task_wdt_reset(); // Reset the watchdog timer
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void handleEncoderTask(void *parameter)
{
  int oldPosition = -999;
  for (;;)
  {
    int newPosition = encoder.getCount();
    if (oldPosition != newPosition)
    {
      Serial.println(newPosition);
      oldPosition = newPosition;
    }
    esp_task_wdt_reset();                 // Reset the watchdog timer
    vTaskDelay(10 / portTICK_PERIOD_MS); // Delay for stability
  }
}
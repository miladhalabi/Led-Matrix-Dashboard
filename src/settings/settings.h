#ifndef _settings
#define _settings

#include <Arduino.h>

/**
 * Everything the user can configure that must survive a reboot.
 *
 * To add a setting: add a field here (with its default), then load it in settings::load(),
 * and add a setter in settings.cpp that validates the value and saves it.
 */
const int32_t UTC_OFFSET_UNKNOWN = INT32_MIN;

struct Settings
{
  uint8_t alarmHour = 0;     // 0-23
  uint8_t alarmMinute = 0;   // 0-59
  bool alarmEnabled = false;
  bool prayerEnabled = false;
  uint8_t volume = 20;       // 0-30 (DFPlayer range)
  uint8_t music = 1;         // alarm track number on the SD card
  uint8_t brightness = 4;    // 1-8 (matrix intensity)

  bool clockSync = true;     // set the clock from the internet

  bool nightEnabled = false; // dim the matrix at night
  uint16_t nightStart = 22 * 60; // minutes since midnight
  uint16_t nightEnd = 6 * 60;
  uint8_t nightBrightness = 0; // 0-8

  char city[64] = "Damascus, Syria"; // only shown to the user; the coordinates are what counts
  float latitude = 33.5138f;
  float longitude = 36.2765f;
  int32_t utcOffset = 3 * 3600; // seconds, daylight saving included. Kept up to date by the weather.
  uint8_t prayerMethod = 8;     // see prayerTime/methods.h
};

namespace settings
{
  /** Reads everything from flash. Call once in setup(), before any task starts. */
  void load();

  /** Thread-safe copy of the current values. Cheap; call it wherever a value is needed. */
  Settings get();

  // Setters validate (clamp) the value, update the in-memory copy and save it to flash.
  void setAlarmTime(int hour, int minute);
  void setAlarmEnabled(bool enabled);
  void setPrayerEnabled(bool enabled);
  void setVolume(int volume);
  void setMusic(int track);
  void setBrightness(int brightness);
  void setClockSync(bool enabled);
  void setNightEnabled(bool enabled);
  void setNightHours(int startMinute, int endMinute, int brightness); // also turns night mode on
  void setLocation(const String &city, float latitude, float longitude); // the UTC offset becomes unknown
  void setUtcOffset(int32_t seconds);
  void setPrayerMethod(int method);

  /** Last text the user sent to scroll on the matrix. */
  String lastMessage();
  void setLastMessage(const String &message);
}

#endif

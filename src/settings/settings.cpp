#include "settings.h"
#include <Preferences.h>

namespace settings
{
  namespace
  {
    // Same flash namespace and keys the firmware has always used, so a device that is
    // updated keeps its saved settings.
    const char *const NAMESPACE = "store";
    const char *const KEY_ALARM_HOUR = "alarmHour";
    const char *const KEY_ALARM_MINUTE = "alarmMins";
    const char *const KEY_ALARM_STATE = "almState"; // "ON" / "OFF"
    const char *const KEY_PRAYER_STATE = "prayState"; // "ON" / "OFF"
    const char *const KEY_VOLUME = "AlarmVolume";
    const char *const KEY_MUSIC = "AlarmMusic";
    const char *const KEY_BRIGHTNESS = "br";
    const char *const KEY_MESSAGE = "LastMessge";
    const char *const KEY_CLOCK_SYNC = "clockSync"; // "ON" / "OFF"
    const char *const KEY_NIGHT_STATE = "nightState"; // "ON" / "OFF"
    const char *const KEY_NIGHT_START = "nightStart";
    const char *const KEY_NIGHT_END = "nightEnd";
    const char *const KEY_NIGHT_BRIGHTNESS = "nightBr";
    const char *const KEY_CITY = "city";
    const char *const KEY_LATITUDE = "latitude";
    const char *const KEY_LONGITUDE = "longitude";
    const char *const KEY_UTC_OFFSET = "utcOffset";
    const char *const KEY_METHOD = "prayMethod";

    Settings current;
    String message;
    SemaphoreHandle_t lock = nullptr;
    Preferences prefs;

    // Held while touching `current`, `message` or flash, so tasks never see half-written values.
    struct Guard
    {
      Guard()
      {
        if (lock)
          xSemaphoreTake(lock, portMAX_DELAY);
      }
      ~Guard()
      {
        if (lock)
          xSemaphoreGive(lock);
      }
    };

    void saveInt(const char *key, int value)
    {
      prefs.begin(NAMESPACE, false);
      prefs.putInt(key, value);
      prefs.end();
    }

    void saveString(const char *key, const String &value)
    {
      prefs.begin(NAMESPACE, false);
      prefs.putString(key, value);
      prefs.end();
    }

    void saveFlag(const char *key, bool on) { saveString(key, on ? "ON" : "OFF"); }
  }

  void load()
  {
    if (!lock)
      lock = xSemaphoreCreateMutex();
    Guard guard;

    prefs.begin(NAMESPACE, false);
    current.alarmHour = constrain(prefs.getInt(KEY_ALARM_HOUR, 0), 0, 23);
    current.alarmMinute = constrain(prefs.getInt(KEY_ALARM_MINUTE, 0), 0, 59);
    current.alarmEnabled = prefs.getString(KEY_ALARM_STATE, "OFF") == "ON";
    current.prayerEnabled = prefs.getString(KEY_PRAYER_STATE, "OFF") == "ON";
    current.volume = constrain(prefs.getInt(KEY_VOLUME, 20), 0, 30);
    current.music = constrain(prefs.getInt(KEY_MUSIC, 1), 0, 255);
    current.brightness = constrain(prefs.getInt(KEY_BRIGHTNESS, 4), 1, 8);
    message = prefs.getString(KEY_MESSAGE, "");

    const Settings defaults;
    current.clockSync = prefs.getString(KEY_CLOCK_SYNC, "ON") == "ON";
    current.nightEnabled = prefs.getString(KEY_NIGHT_STATE, "OFF") == "ON";
    current.nightStart = constrain(prefs.getInt(KEY_NIGHT_START, defaults.nightStart), 0, 1439);
    current.nightEnd = constrain(prefs.getInt(KEY_NIGHT_END, defaults.nightEnd), 0, 1439);
    current.nightBrightness = constrain(prefs.getInt(KEY_NIGHT_BRIGHTNESS, defaults.nightBrightness), 0, 8);
    strlcpy(current.city, prefs.getString(KEY_CITY, defaults.city).c_str(), sizeof(current.city));
    current.latitude = prefs.getFloat(KEY_LATITUDE, defaults.latitude);
    current.longitude = prefs.getFloat(KEY_LONGITUDE, defaults.longitude);
    current.utcOffset = prefs.getInt(KEY_UTC_OFFSET, defaults.utcOffset);
    current.prayerMethod = constrain(prefs.getInt(KEY_METHOD, defaults.prayerMethod), 0, 99);
    prefs.end();
  }

  Settings get()
  {
    Guard guard;
    return current;
  }

  void setAlarmTime(int hour, int minute)
  {
    Guard guard;
    current.alarmHour = constrain(hour, 0, 23);
    current.alarmMinute = constrain(minute, 0, 59);
    saveInt(KEY_ALARM_HOUR, current.alarmHour);
    saveInt(KEY_ALARM_MINUTE, current.alarmMinute);
  }

  void setAlarmEnabled(bool enabled)
  {
    Guard guard;
    current.alarmEnabled = enabled;
    saveFlag(KEY_ALARM_STATE, enabled);
  }

  void setPrayerEnabled(bool enabled)
  {
    Guard guard;
    current.prayerEnabled = enabled;
    saveFlag(KEY_PRAYER_STATE, enabled);
  }

  void setVolume(int volume)
  {
    Guard guard;
    current.volume = constrain(volume, 0, 30);
    saveInt(KEY_VOLUME, current.volume);
  }

  void setMusic(int track)
  {
    Guard guard;
    current.music = constrain(track, 0, 255);
    saveInt(KEY_MUSIC, current.music);
  }

  void setBrightness(int brightness)
  {
    Guard guard;
    current.brightness = constrain(brightness, 1, 8);
    saveInt(KEY_BRIGHTNESS, current.brightness);
  }

  void setClockSync(bool enabled)
  {
    Guard guard;
    current.clockSync = enabled;
    saveFlag(KEY_CLOCK_SYNC, enabled);
  }

  void setNightEnabled(bool enabled)
  {
    Guard guard;
    current.nightEnabled = enabled;
    saveFlag(KEY_NIGHT_STATE, enabled);
  }

  void setNightHours(int startMinute, int endMinute, int brightness)
  {
    Guard guard;
    current.nightStart = constrain(startMinute, 0, 1439);
    current.nightEnd = constrain(endMinute, 0, 1439);
    current.nightBrightness = constrain(brightness, 0, 8);
    current.nightEnabled = true;
    saveInt(KEY_NIGHT_START, current.nightStart);
    saveInt(KEY_NIGHT_END, current.nightEnd);
    saveInt(KEY_NIGHT_BRIGHTNESS, current.nightBrightness);
    saveFlag(KEY_NIGHT_STATE, true);
  }

  void setLocation(const String &city, float latitude, float longitude)
  {
    Guard guard;
    strlcpy(current.city, city.c_str(), sizeof(current.city));
    current.latitude = constrain(latitude, -90.0f, 90.0f);
    current.longitude = constrain(longitude, -180.0f, 180.0f);
    current.utcOffset = UTC_OFFSET_UNKNOWN;
    saveString(KEY_CITY, current.city);
    saveInt(KEY_UTC_OFFSET, current.utcOffset);
    prefs.begin(NAMESPACE, false);
    prefs.putFloat(KEY_LATITUDE, current.latitude);
    prefs.putFloat(KEY_LONGITUDE, current.longitude);
    prefs.end();
  }

  void setUtcOffset(int32_t seconds)
  {
    Guard guard;
    if (seconds == current.utcOffset)
      return; // called every hour; do not wear out the flash
    current.utcOffset = seconds;
    saveInt(KEY_UTC_OFFSET, seconds);
  }

  void setPrayerMethod(int method)
  {
    Guard guard;
    current.prayerMethod = constrain(method, 0, 99);
    saveInt(KEY_METHOD, current.prayerMethod);
  }

  String lastMessage()
  {
    Guard guard;
    return message;
  }

  void setLastMessage(const String &text)
  {
    Guard guard;
    message = text;
    saveString(KEY_MESSAGE, message);
  }
}

#pragma once
#include <Arduino.h>

/** The clock's flash memory: one text file (--state), written after every change. */
class Preferences
{
public:
  static void open(const std::string &file);

  void begin(const char *space, bool) { space_ = space; }
  void end() {}
  String getString(const char *key, const String &fallback);
  int getInt(const char *key, int fallback) { return atoi(getString(key, String(fallback)).c_str()); }
  float getFloat(const char *key, float fallback)
  {
    const String text = getString(key, "");
    return text.length() ? strtof(text.c_str(), nullptr) : fallback;
  }
  void putString(const char *key, const String &value);
  void putInt(const char *key, int value) { putString(key, String(value)); }
  void putFloat(const char *key, float value)
  {
    char text[32];
    snprintf(text, sizeof(text), "%.9g", value);
    putString(key, text);
  }

private:
  std::string space_;
};

#include "protocol.h"
#include <ArduinoJson.h>
#include <ctype.h>
#include <formaters/formaters.h>
#include <parsers/parsers.h>
#include <textUtils/textUtils.h>

namespace protocol
{
  namespace
  {
    typedef SettingsChange Change;

    String write(const JsonDocument &doc)
    {
      String text;
      serializeJson(doc, text);
      return text;
    }

    void readFlag(JsonObjectConst from, const char *key, Change &change, Change::Field field, bool &value)
    {
      if (!from[key].is<bool>())
        return;
      value = from[key];
      change.fields |= field;
    }

    void readNumber(JsonObjectConst from, const char *key, Change &change, Change::Field field, int &value)
    {
      if (!from[key].is<int>())
        return;
      value = from[key];
      change.fields |= field;
    }

    // "07:30"
    void readTime(JsonObjectConst from, const char *key, Change &change, Change::Field field, int &minuteOfDay)
    {
      int hour, minute;
      if (!parseTime24(from[key] | "", hour, minute))
        return;
      minuteOfDay = hour * 60 + minute;
      change.fields |= field;
    }

    Change readChange(JsonObjectConst from)
    {
      Change change;
      readTime(from, "alarm", change, Change::ALARM, change.alarm);
      readFlag(from, "alarmOn", change, Change::ALARM_ON, change.alarmOn);
      readFlag(from, "azanOn", change, Change::AZAN_ON, change.azanOn);
      readNumber(from, "volume", change, Change::VOLUME, change.volume);
      readNumber(from, "music", change, Change::MUSIC, change.music);
      readNumber(from, "brightness", change, Change::BRIGHTNESS, change.brightness);
      readFlag(from, "clockSync", change, Change::CLOCK_SYNC, change.clockSync);
      readFlag(from, "nightOn", change, Change::NIGHT_ON, change.nightOn);
      readTime(from, "nightStart", change, Change::NIGHT_START, change.nightStart);
      readTime(from, "nightEnd", change, Change::NIGHT_END, change.nightEnd);
      readNumber(from, "nightBrightness", change, Change::NIGHT_BRIGHTNESS, change.nightBrightness);
      readNumber(from, "method", change, Change::METHOD, change.method);
      if (from["city"].is<const char *>())
      {
        change.city = from["city"].as<const char *>();
        change.fields |= Change::CITY;
      }
      return change;
    }

    // Line breaks and other control characters would show as symbols on the matrix (1 to 6 are the weather icons).
    String withoutControls(const char *text)
    {
      String clean;
      for (; *text; text++)
        clean += (uint8_t)*text < 0x20 ? ' ' : *text;
      clean.trim();
      return clean;
    }

    bool isPairingCode(const String &code)
    {
      if (code.length() < 4 || code.length() > 8)
        return false;
      for (unsigned int i = 0; i < code.length(); i++)
      {
        if (!isalnum((unsigned char)code[i]))
          return false;
      }
      return true;
    }

    bool readAction(const String &name, Action &action)
    {
      if (name == "stop")
        action = Action::Stop;
      else if (name == "ring")
        action = Action::Ring;
      else if (name == "prayer")
        action = Action::Prayer;
      else
        return false;
      return true;
    }
  }

  Command parse(const char *text, size_t length)
  {
    Command command;
    if (length == 0 || length > MAX_INCOMING)
      return command;
    DynamicJsonDocument doc(length + 1024);
    if (deserializeJson(doc, text, length))
      return command;

    const JsonObjectConst message = doc.as<JsonObjectConst>();
    const String type = message["type"] | "";
    command.number = message["n"] | 0u;
    if (type == "welcome")
    {
      command.type = CommandType::Welcome;
      const String code = message["code"] | "";
      if (isPairingCode(code))
        command.code = code;
    }
    else if (type == "refused")
    {
      command.type = CommandType::Refused;
    }
    else if (type == "set")
    {
      command.change = readChange(message["settings"]);
      if (command.change.fields)
        command.type = CommandType::Set;
    }
    else if (type == "message" && message["text"].is<const char *>())
    {
      command.text = withoutControls(message["text"]);
      command.type = CommandType::Message;
    }
    else if (type == "do" && readAction(message["action"] | "", command.action))
    {
      command.type = CommandType::Do;
    }
    else if (type == "look")
    {
      command.type = CommandType::Look;
    }
    else if (type == "update")
    {
      FirmwareUpdate &update = command.update;
      update.version = message["version"] | "";
      update.size = message["size"] | 0u;
      update.sha256 = message["sha256"] | "";
      update.signature = message["signature"] | "";
      if (update.version.length() && update.size && isSha256(update.sha256) && update.signature.length())
        command.type = CommandType::Update;
    }
    return command;
  }

  bool parseRegistration(const char *text, size_t length, String &id, String &secret)
  {
    if (length == 0 || length > MAX_INCOMING)
      return false;
    DynamicJsonDocument doc(length + 512);
    if (deserializeJson(doc, text, length))
      return false;
    const String newId = doc["id"] | "";
    const String newSecret = doc["secret"] | "";
    if (newId.length() == 0 || newSecret.length() == 0)
      return false;
    id = newId;
    secret = newSecret;
    return true;
  }

  const char *const REGISTRATION = "{\"kind\":\"clock\"}";

  String hello(const String &id, const String &secret, const String &version)
  {
    StaticJsonDocument<512> doc;
    doc["id"] = id;
    doc["secret"] = secret;
    doc["version"] = version;
    return write(doc);
  }

  String settingsReport(const Settings &settings, const String &message)
  {
    DynamicJsonDocument doc(1024 + message.length());
    doc["cmd"] = "settings";
    doc["alarm"] = formatTime24(settings.alarmHour * 60 + settings.alarmMinute);
    doc["alarmOn"] = settings.alarmEnabled;
    doc["azanOn"] = settings.prayerEnabled;
    doc["volume"] = settings.volume;
    doc["music"] = settings.music;
    doc["brightness"] = settings.brightness;
    doc["clockSync"] = settings.clockSync;
    doc["nightOn"] = settings.nightEnabled;
    doc["nightStart"] = formatTime24(settings.nightStart);
    doc["nightEnd"] = formatTime24(settings.nightEnd);
    doc["nightBrightness"] = settings.nightBrightness;
    doc["method"] = settings.prayerMethod;
    doc["city"] = settings.city;
    doc["message"] = message;
    return write(doc);
  }

  String statusReport(const Status &status)
  {
    StaticJsonDocument<768> doc;
    doc["cmd"] = "status";
    doc["version"] = status.version;
    doc["ringing"] = status.ringing;
    doc["time"] = status.time;
    JsonArray prayers = doc.createNestedArray("prayers");
    for (const String &time : status.prayers)
      prayers.add(time);
    doc["heap"] = status.freeHeap;
    doc["block"] = status.largestBlock;
    doc["rssi"] = status.rssi;
    doc["uptime"] = status.uptimeSeconds;
    return write(doc);
  }

  String answer(uint32_t number, bool ok, const String &text)
  {
    DynamicJsonDocument doc(256 + text.length());
    doc["cmd"] = "answer";
    doc["n"] = number;
    doc["ok"] = ok;
    doc["text"] = text;
    return write(doc);
  }

  String updateFailed(const char *reason)
  {
    StaticJsonDocument<128> doc;
    doc["cmd"] = "update";
    doc["failed"] = reason;
    return write(doc);
  }

  void screen(const uint8_t columns[SCREEN_COLUMNS], uint8_t out[SCREEN_BYTES])
  {
    out[0] = SCREEN_TYPE;
    memcpy(out + 1, columns, SCREEN_COLUMNS);
  }
}

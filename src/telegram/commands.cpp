#include <Arduino.h>
#include <time/time.h>
#include <setters/setters.h>
#include <formaters/formaters.h>
#include <flashUtils/flashUtils.h>
#include <usersManagement/usersManagement.h>
#include <prayerTime/prayerTime.h>
#include <prayerTime/azanSchedule.h>
#include <prayerTime/methods.h>
#include <location/location.h>
#include <nightMode/nightMode.h>
#include <parsers/parsers.h>
#include <rtcClock/clockSync.h>
#include <settings/settings.h>
#include <textUtils/textUtils.h>
#include <telegram/telegram.h>
#include "internal.h"

/**
 * Text commands. To add one: write a handler below and add a line to COMMANDS.
 * A handler returns true when it dealt with the message (including replying "Invalid values"),
 * or false to let the text be scrolled on the matrix like any other message.
 */
namespace
{
  typedef bool (*Handler)(TBMessage &msg, const String &text);

  struct Command
  {
    const char *name; // the first word of the message (up to a space or comma), or the whole message
    bool ownerOnly;
    Handler run;
  };

  void reply(TBMessage &msg, const String &text) { bot.sendMessage(msg, text); }
  void invalid(TBMessage &msg) { reply(msg, "Invalid values"); }

  // "07:30 PM"
  String clock12(int hour, int minute)
  {
    bool pm = false;
    String t = formatTime12Hour(hour, minute, pm);
    return t + (pm ? " PM" : " AM");
  }

  bool cmdStart(TBMessage &msg, const String &)
  {
    showMainMenu(msg);
    return true;
  }

  bool cmdRing(TBMessage &msg, const String &)
  {
    ringSent = true;
    reply(msg, "ringing...");
    return true;
  }

  // "update <sha256 of the .bin>" - the hash is how the device knows it got the file you meant.
  bool cmdUpdate(TBMessage &msg, const String &text)
  {
    if (!hasFirmware())
    {
      reply(msg, "No firmware file received yet. Send a .bin file first.");
      return true;
    }
    String hash = text.substring(6);
    hash.trim();
    if (!isSha256(hash))
    {
      reply(msg, "To confirm, send:\nupdate <sha256 of the file>\n\nOn your computer: sha256sum firmware.bin");
      return true;
    }
    startOtaUpdate(msg, hash);
    return true;
  }

  bool cmdPrayTimes(TBMessage &msg, const String &)
  {
    const PrayerTimes times = prayerTimes();
    String response = "Prayer Times for Today\n";
    response += String(settings::get().city) + "\n";
    response += "-----------------------\n";
    for (int i = 0; i < PRAYER_COUNT; i++)
      response += String(PRAYER_NAMES[i]) + ": " + (times.at[i].length() ? times.at[i] : String("--")) + "\n";

    const DateTime now = rtcNow();
    int index = 0, left = 0;
    if (nextPrayer(now.hour() * 60 + now.minute(), times.at, PRAYER_COUNT, index, left))
      response += String("Next: ") + PRAYER_NAMES[index] + (left == 0 ? String(" now") : " in " + formatDuration(left));
    reply(msg, response);
    return true;
  }

  bool cmdAlarm(TBMessage &msg, const String &text)
  {
    if (!alarmSetter(text))
    {
      invalid(msg);
      return true;
    }
    const Settings cfg = settings::get();
    reply(msg, cfg.alarmEnabled ? "alarm on " + clock12(cfg.alarmHour, cfg.alarmMinute) : String("alarm off"));
    return true;
  }

  bool cmdAzan(TBMessage &msg, const String &text)
  {
    if (azanSetter(text))
      reply(msg, String("azan ") + (settings::get().prayerEnabled ? "ON" : "OFF"));
    else
      invalid(msg);
    return true;
  }

  bool cmdVolume(TBMessage &msg, const String &text)
  {
    if (volumeSetter(text))
      reply(msg, "volume on " + String(settings::get().volume));
    else
      invalid(msg);
    return true;
  }

  // "city Tripoli, Lebanon", or "city" to see the current one
  bool cmdCity(TBMessage &msg, const String &text)
  {
    String city = removeStartWord(text, "city");
    city.trim();
    if (city.length() == 0)
      reply(msg, String("City: ") + settings::get().city + "\nTo change it, send for example:\ncity Tripoli, Lebanon");
    else
      changeCity(msg, city);
    return true;
  }

  // "method 5", or "method" for the list
  bool cmdMethod(TBMessage &msg, const String &text)
  {
    String number = removeStartWord(text, "method");
    number.trim();
    const int id = number.toInt();
    if (number == String(id) && prayerMethodName(id))
    {
      settings::setPrayerMethod(id);
      requestPrayerRefresh();
      reply(msg, String("Prayer times now use: ") + prayerMethodName(id));
      return true;
    }
    String list = "To choose how prayer times are calculated, send for example: method 5\n";
    for (const PrayerMethod &method : PRAYER_METHODS)
      list += "\n" + String((int)method.id) + " - " + method.name + (method.id == settings::get().prayerMethod ? " (now)" : "");
    reply(msg, list);
    return true;
  }

  // "night on", "night off" or "night 22:00-06:00 0" (hours and an optional brightness)
  bool cmdNight(TBMessage &msg, const String &text)
  {
    String wanted = removeStartWord(text, "night");
    wanted.trim();
    Settings cfg = settings::get();
    int start = 0, end = 0, level = cfg.nightBrightness;
    if (wanted.equalsIgnoreCase("on") || wanted.equalsIgnoreCase("off"))
      settings::setNightEnabled(wanted.equalsIgnoreCase("on"));
    else if (parseNightHours(wanted, start, end, level))
      settings::setNightHours(start, end, level);
    else if (wanted.length() > 0)
    {
      reply(msg, "Send the hours in 24-hour form, for example:\nnight 22:00-06:00\nor with a brightness from 0 to 8:\nnight 22:00-06:00 2");
      return true;
    }
    cfg = settings::get();
    reply(msg, "Night mode is " + String(cfg.nightEnabled ? "ON" : "OFF") + ", " + formatTime24(cfg.nightStart) + "-" +
                   formatTime24(cfg.nightEnd) + ", brightness " + String((int)cfg.nightBrightness));
    return true;
  }

  // "sync on" / "sync off"
  bool cmdSync(TBMessage &msg, const String &text)
  {
    String wanted = removeStartWord(text, "sync");
    wanted.trim();
    if (wanted.equalsIgnoreCase("on") || wanted.equalsIgnoreCase("off"))
      settings::setClockSync(wanted.equalsIgnoreCase("on"));
    else if (wanted.length() > 0)
    {
      invalid(msg);
      return true;
    }
    reply(msg, !settings::get().clockSync ? "The clock is set by hand."
               : clockSyncWorking()       ? "The clock sets itself from the internet."
                                          : "The clock will set itself as soon as the internet time arrives.");
    return true;
  }

  bool cmdTime(TBMessage &msg, const String &text)
  {
    if (clockSyncWorking())
    {
      reply(msg, CLOCK_IS_AUTOMATIC);
      return true;
    }
    if (!timeSetter(text))
    {
      invalid(msg);
      return true;
    }
    DateTime now = rtcNow();
    reply(msg, "Time Setted On " + clock12(now.hour(), now.minute()));
    return true;
  }

  bool cmdDate(TBMessage &msg, const String &text)
  {
    if (clockSyncWorking())
    {
      reply(msg, CLOCK_IS_AUTOMATIC);
      return true;
    }
    if (!dateSetter(text))
    {
      invalid(msg);
      return true;
    }
    DateTime now = rtcNow();
    reply(msg, "Date Setted On " + String(now.year()) + "/" + String(now.month()) + "/" + String(now.day()));
    return true;
  }

  bool cmdAddUser(TBMessage &msg, const String &text)
  {
    if (addUser(ChatIDs, ChatIDsLength, text))
    {
      reply(msg, "User Added");
      loadStringArray("usersArray", ChatIDs, ChatIDsLength);
    }
    else
      invalid(msg);
    return true;
  }

  bool cmdRemoveUser(TBMessage &msg, const String &text)
  {
    if (removeUser(ChatIDs, ChatIDsLength, text))
    {
      reply(msg, "User Removed");
      loadStringArray("usersArray", ChatIDs, ChatIDsLength);
    }
    else
      invalid(msg);
    return true;
  }

  bool cmdListUsers(TBMessage &msg, const String &)
  {
    String users = listUsers(ChatIDs, ChatIDsLength);
    reply(msg, users == "" ? String("No Users") : users);
    return true;
  }

  const Command COMMANDS[] = {
      {"/start", false, cmdStart},
      {"help", false, cmdStart},
      {"ring", false, cmdRing},
      {"praytime", false, cmdPrayTimes},
      {"/praytimes", false, cmdPrayTimes},
      {"alarm", false, cmdAlarm},
      {"azan", false, cmdAzan},
      {"volume", false, cmdVolume},
      {"time", false, cmdTime},
      {"date", false, cmdDate},
      {"sync", false, cmdSync},
      {"night", false, cmdNight},
      {"city", false, cmdCity},
      {"method", false, cmdMethod},
      // Changing who may use the bot, or flashing new firmware, is for the owner only.
      {"update", true, cmdUpdate},
      {"add", true, cmdAddUser},
      {"remove", true, cmdRemoveUser},
      {"list users", true, cmdListUsers},
  };
}

void setScrollMessage(const String &text)
{
  scrolling.set(text);
  settings::setLastMessage(text);
}

const char *const CLOCK_IS_AUTOMATIC = "The clock sets itself from the internet. To set it by hand, first send: sync off";

void changeCity(TBMessage &msg, const String &city)
{
  String answer;
  if (setCityByName(city, answer))
  {
    requestPrayerRefresh();
    answer = "Location: " + answer + "\nPrayer times, weather and clock will follow in a moment.";
  }
  reply(msg, answer);
}

bool runTextCommand(TBMessage &msg, const String &text)
{
  const String word = firstWord(text);
  for (const Command &command : COMMANDS)
  {
    if (word != command.name && text != command.name)
      continue;
    if (command.ownerOnly && !isOwner(msg))
    {
      reply(msg, "Only the owner can do that.");
      return true;
    }
    return command.run(msg, text);
  }
  return false;
}

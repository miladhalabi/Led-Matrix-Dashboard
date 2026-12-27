#include "session.h"
#include <WiFi.h>
#include <arabic/arabicText.h>
#include <display/pages.h>
#include <display/screenCopy.h>
#include <location/location.h>
#include <parsers/parsers.h>
#include <prayerTime/azanSchedule.h>
#include <prayerTime/methods.h>
#include <prayerTime/prayerTime.h>
#include <settings/settings.h>
#include <telegram/telegram.h>
#include <time/time.h>
#include <version/version.h>

using protocol::SettingsChange;

namespace
{
  const unsigned long SETTINGS_CHECK_MS = 1000; // the knob and Telegram change settings too
  const unsigned long STATUS_MS = 10000;
  const unsigned long WATCH_MS = 5000; // the server repeats "look" while somebody is watching
  const unsigned long SCREEN_MS = 40;  // at most 25 pictures a second
  const unsigned int MAX_LATIN_BYTES = 511; // the text buffer of the message page
}

void ServerSession::opened(const String &id, const String &secret)
{
  closed();
  refused_ = false;
  link_.sendText(protocol::hello(id, secret, FIRMWARE_VERSION));
}

void ServerSession::closed()
{
  welcomed_ = false;
  watched_ = false;
  setPairingCode("");
}

void ServerSession::received(const char *text, size_t length)
{
  run(protocol::parse(text, length));
}

void ServerSession::run(const protocol::Command &command)
{
  using protocol::CommandType;

  if (command.type == CommandType::Refused)
  {
    refused_ = true;
    return;
  }
  if (command.type == CommandType::Welcome)
  {
    welcomed_ = true;
    setPairingCode(command.code);
    reportSettings(true);
    reportStatus();
    return;
  }
  if (!welcomed_)
    return;

  switch (command.type)
  {
  case CommandType::Set:
    change(command.change);
    break;
  case CommandType::Message:
    showMessage(command.text);
    break;
  case CommandType::Do:
    doAction(command.action);
    break;
  case CommandType::Look:
    if (!watched_)
      sentScreen_ = 0; // start with a picture, even if nothing moves
    watched_ = true;
    lastLook_ = millis();
    break;
  case CommandType::Update:
    link_.sendText(protocol::updateFailed("unsupported")); // step 7 of the plan
    break;
  default:
    break;
  }
}

void ServerSession::change(const SettingsChange &change)
{
  const Settings before = settings::get();

  if (change.has(SettingsChange::ALARM))
    settings::setAlarmTime(change.alarm / 60, change.alarm % 60);
  if (change.has(SettingsChange::ALARM_ON))
    settings::setAlarmEnabled(change.alarmOn);
  if (change.has(SettingsChange::AZAN_ON))
    settings::setPrayerEnabled(change.azanOn);
  if (change.has(SettingsChange::VOLUME))
  {
    settings::setVolume(change.volume);
    player.volume(settings::get().volume);
  }
  if (change.has(SettingsChange::MUSIC))
    settings::setMusic(change.music);
  if (change.has(SettingsChange::BRIGHTNESS))
    settings::setBrightness(change.brightness);
  if (change.has(SettingsChange::CLOCK_SYNC))
    settings::setClockSync(change.clockSync);

  if (change.has(SettingsChange::NIGHT_START) || change.has(SettingsChange::NIGHT_END) || change.has(SettingsChange::NIGHT_BRIGHTNESS))
  {
    const int start = change.has(SettingsChange::NIGHT_START) ? change.nightStart : before.nightStart;
    const int end = change.has(SettingsChange::NIGHT_END) ? change.nightEnd : before.nightEnd;
    settings::setNightHours(start, end, change.has(SettingsChange::NIGHT_BRIGHTNESS) ? change.nightBrightness : before.nightBrightness);
    if (!change.has(SettingsChange::NIGHT_ON))
      settings::setNightEnabled(before.nightEnabled); // setNightHours turns it on
  }
  if (change.has(SettingsChange::NIGHT_ON))
    settings::setNightEnabled(change.nightOn);

  if (change.has(SettingsChange::METHOD) && prayerMethodName(change.method))
  {
    settings::setPrayerMethod(change.method);
    requestPrayerRefresh();
  }
  if (change.has(SettingsChange::CITY))
  {
    String text;
    const bool found = setCityByName(change.city, text);
    if (found)
      requestPrayerRefresh();
    link_.sendText(protocol::answer("city", found, text));
  }
  reportSettings(true); // always, so the app also sees which values were corrected or refused
}

void ServerSession::showMessage(const String &text)
{
  const bool animation = text.startsWith("anim,");
  if (animation)
  {
    uint8_t *data = nullptr;
    uint8_t frames, width;
    const bool good = parseSpriteData(text, data, frames, width);
    delete[] data;
    if (!good)
    {
      link_.sendText(protocol::answer("message", false, "This animation is damaged or too large"));
      return;
    }
  }
  if (text.length() > protocol::MAX_MESSAGE_BYTES || (!animation && !hasArabic(text) && text.length() > MAX_LATIN_BYTES))
  {
    link_.sendText(protocol::answer("message", false, "This text is too long"));
    return;
  }
  scrolling.set(text);
  settings::setLastMessage(text);
  requestPage("message");
  link_.sendText(protocol::answer("message", true, ""));
  reportSettings(true);
}

void ServerSession::doAction(protocol::Action action)
{
  switch (action)
  {
  case protocol::Action::Stop:
    stopRinging();
    break;
  case protocol::Action::Ring:
    ringSent = true;
    break;
  case protocol::Action::Prayer:
    if (prayerTimesValid(prayerTimes().at, PRAYER_COUNT))
      requestPage("prayer");
    else
      link_.sendText(protocol::answer("prayer", false, "The prayer times are not known yet"));
    break;
  }
}

void ServerSession::reportSettings(bool always)
{
  lastSettings_ = millis();
  const String report = protocol::settingsReport(settings::get(), settings::lastMessage());
  if (!always && report == reported_)
    return;
  reported_ = report;
  link_.sendText(report);
}

void ServerSession::reportStatus()
{
  lastStatus_ = millis();
  ringing_ = isRinging();

  protocol::Status status;
  status.version = FIRMWARE_VERSION;
  status.ringing = ringing_;
  const PrayerTimes times = prayerTimes();
  for (int i = 0; i < PRAYER_COUNT; i++)
    status.prayers[i] = times.at[i];
  status.freeHeap = ESP.getFreeHeap();
  status.largestBlock = ESP.getMaxAllocHeap();
  status.rssi = WiFi.RSSI();
  status.uptimeSeconds = millis() / 1000;
  link_.sendText(protocol::statusReport(status));
}

void ServerSession::sendScreen()
{
  uint8_t columns[protocol::SCREEN_COLUMNS];
  const uint32_t version = screenCopy(columns);
  if (version == sentScreen_)
    return;
  sentScreen_ = version;
  lastScreen_ = millis();
  uint8_t message[protocol::SCREEN_BYTES];
  protocol::screen(columns, message);
  link_.sendBinary(message, sizeof(message));
}

void ServerSession::tick()
{
  if (!welcomed_)
    return;
  const unsigned long now = millis();
  if (now - lastSettings_ >= SETTINGS_CHECK_MS)
    reportSettings(false);
  if (now - lastStatus_ >= STATUS_MS || isRinging() != ringing_)
    reportStatus();
  if (watched_ && now - lastLook_ > WATCH_MS)
    watched_ = false;
  if (watched_ && now - lastScreen_ >= SCREEN_MS)
    sendScreen();
}

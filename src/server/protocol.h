#ifndef _serverProtocol
#define _serverProtocol

#include <Arduino.h>
#include <settings/settings.h>

/**
 * The messages between the clock and a Big Matrix server (see BIG_MATRIX_PLAN.md).
 * Only text in and text out: no WiFi and no hardware, so the unit tests and the simulator use the same code.
 */
namespace protocol
{
  const size_t MAX_INCOMING = 4096;      // longer messages are ignored
  const size_t MAX_MESSAGE_BYTES = 1100; // the longest text for the matrix (both kinds of animations fit)
  const int SCREEN_COLUMNS = 32;
  const size_t SCREEN_BYTES = 1 + SCREEN_COLUMNS;
  const uint8_t SCREEN_TYPE = 3; // the first byte. 1 and 2 are pictures of the color panels

  // ---- from the server

  enum class CommandType
  {
    Unknown, // damaged, or something this firmware does not know: ignore it
    Welcome, // the server knows this clock. `code` is set while nobody owns it
    Refused, // the server does not know this clock (any more): register again
    Set,     // change the settings in `change`
    Message, // scroll `text`
    Do,      // `action`
    Look,    // somebody is watching: send what the matrix shows for the next seconds
    Update,  // a signed firmware is ready
  };

  enum class Action
  {
    Stop,   // the alarm or azan
    Ring,   // play the alarm sound
    Prayer, // show the next prayer now
  };

  /** Some settings to change. Only the fields marked in `fields` have a value. */
  struct SettingsChange
  {
    enum Field : uint16_t
    {
      ALARM = 1 << 0,
      ALARM_ON = 1 << 1,
      AZAN_ON = 1 << 2,
      VOLUME = 1 << 3,
      MUSIC = 1 << 4,
      BRIGHTNESS = 1 << 5,
      CLOCK_SYNC = 1 << 6,
      NIGHT_ON = 1 << 7,
      NIGHT_START = 1 << 8,
      NIGHT_END = 1 << 9,
      NIGHT_BRIGHTNESS = 1 << 10,
      METHOD = 1 << 11,
      CITY = 1 << 12,
    };
    uint16_t fields = 0;
    bool has(Field field) const { return (fields & field) != 0; }

    // Not checked for their range: the setters in settings.cpp do that.
    int alarm = 0; // minutes since midnight, like the two night times
    bool alarmOn = false;
    bool azanOn = false;
    int volume = 0;
    int music = 0;
    int brightness = 0;
    bool clockSync = false;
    bool nightOn = false;
    int nightStart = 0;
    int nightEnd = 0;
    int nightBrightness = 0;
    int method = 0;
    String city;
  };

  struct FirmwareUpdate
  {
    String version;
    uint32_t size = 0;
    String sha256;
    String signature;
  };

  struct Command
  {
    CommandType type = CommandType::Unknown;
    uint32_t number = 0; // the server wants an answer with this number, unless it is 0
    String code;
    SettingsChange change;
    String text;
    Action action = Action::Stop;
    FirmwareUpdate update;
  };

  Command parse(const char *text, size_t length);

  /** Reads the answer to POST /api/device/register. */
  bool parseRegistration(const char *text, size_t length, String &id, String &secret);

  // ---- to the server

  struct Status
  {
    String version;
    bool ringing = false;
    String time; // the clock's own, "14:20"
    String prayers[5]; // "04:35", empty while unknown
    uint32_t freeHeap = 0;
    uint32_t largestBlock = 0;
    int rssi = 0;
    uint32_t uptimeSeconds = 0;
  };

  extern const char *const REGISTRATION; // the body for POST /api/device/register

  String hello(const String &id, const String &secret, const String &version); // must be the first message
  String settingsReport(const Settings &settings, const String &message);
  String statusReport(const Status &status);
  /** How the command with this number went. `text` is for the user: what went wrong, or the city that was found. */
  String answer(uint32_t number, bool ok, const String &text);
  String updateFailed(const char *reason);

  /** What the matrix shows: one byte per column from left to right, lowest bit = top row. */
  void screen(const uint8_t columns[SCREEN_COLUMNS], uint8_t out[SCREEN_BYTES]);
}

#endif

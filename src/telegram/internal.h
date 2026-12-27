#ifndef _telegram_internal
#define _telegram_internal

#include <Arduino.h>
#include <AsyncTelegram2.h>

// Shared by the files in src/telegram/ only. The rest of the firmware uses telegram.h.

extern AsyncTelegram2 bot;

// telegram.cpp
bool isOwner(const TBMessage &msg);

// commands.cpp - plain text commands ("alarm,07:00:am", "ring", ...).
// Returns false when `text` is not a command, so the caller can treat it as a message to scroll.
bool runTextCommand(TBMessage &msg, const String &text);
void setScrollMessage(const String &text);
void changeCity(TBMessage &msg, const String &city); // looks the city up, saves it and replies
extern const char *const CLOCK_IS_AUTOMATIC;        // why the clock cannot be set by hand right now

// menus.cpp - inline keyboards and their button callbacks.
void showMainMenu(TBMessage &msg, bool edit = false);
void runCallback(TBMessage &msg, const String &data);

enum class Awaiting
{
  Nothing,
  Message, // the "Msg" button was pressed
  City,    // the "Change city" button was pressed
};
Awaiting takeAwaiting(); // what the next text is for, once

// ota.cpp - firmware update from a .bin sent to the bot.
void rememberFirmware(const String &filePath);
bool hasFirmware();
void reportOtaResult(); // tells the owner how the last update attempt ended, once
void startOtaUpdate(TBMessage &msg, const String &expectedSha256); // refuses a file with a different SHA-256

#endif

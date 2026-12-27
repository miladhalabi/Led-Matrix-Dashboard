#ifndef _nightMode
#define _nightMode

#include <Arduino.h>

/** True from `start` up to `end` (minutes since midnight). The range may cross midnight. */
bool inNight(int minuteOfDay, int start, int end);

/**
 * Reads "22:00-06:00", optionally followed by a brightness 0-8 ("22:00-06:00 2").
 * `level` is left alone when no brightness is given. Returns false if the text is anything else.
 */
bool parseNightHours(const String &text, int &start, int &end, int &level);

#endif

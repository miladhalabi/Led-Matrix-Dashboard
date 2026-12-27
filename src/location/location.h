#ifndef _deviceLocation
#define _deviceLocation

#include <Arduino.h>

/**
 * Looks up a city ("Homs" or "Tripoli, Lebanon") on the internet and saves it as the device's location.
 * Returns true when it was found. `answer` is a text for the user either way.
 * Blocks for up to ten seconds.
 */
bool setCityByName(const String &text, String &answer);

#endif

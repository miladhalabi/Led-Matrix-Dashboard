#pragma once
#include <Arduino.h>

// The simulated clock never needs the WiFi setup page.
inline bool waitingForFirstSetup() { return false; }
inline const char *setupWifiName() { return ""; }
inline const char *setupWifiPassword() { return ""; }

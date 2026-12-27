#pragma once
#include <Arduino.h>

struct WiFiClientSecure
{
  void setInsecure() {}
  void setHandshakeTimeout(unsigned long) {}
  void stop() {}
};

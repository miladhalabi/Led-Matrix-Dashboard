#pragma once

enum
{
  WL_DISCONNECTED = 6,
  WL_CONNECTED = 3,
};

struct WiFiClass
{
  bool online = false; // --online: weather, prayer times and city search from the internet
  int status() const { return online ? WL_CONNECTED : WL_DISCONNECTED; }
  int RSSI() const { return -50; }
};
extern WiFiClass WiFi;

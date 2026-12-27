#pragma once
#include <Arduino.h>
#include <WiFiClientSecure.h>

#define HTTP_CODE_OK 200

/** Downloads with the curl program. */
class HTTPClient
{
public:
  void begin(const String &url) { url_ = url; }
  void begin(WiFiClientSecure &, const String &url) { url_ = url; }
  void setConnectTimeout(int) {}
  void setTimeout(int) {}
  int GET();
  String getString() { return body_; }
  void end() {}

private:
  String url_, body_;
};

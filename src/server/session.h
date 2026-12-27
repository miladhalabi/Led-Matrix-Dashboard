#ifndef _serverSession
#define _serverSession

#include <Arduino.h>
#include "protocol.h"

/**
 * One conversation with the server: reports the settings and what the matrix shows, and carries out commands.
 * It does not know how messages travel. Whoever owns the connection implements Link and calls opened(),
 * received(), tick() and closed(), all from the same task.
 */
class ServerSession
{
public:
  class Link
  {
  public:
    virtual ~Link() {}
    virtual void sendText(const String &text) = 0;
    virtual void sendBinary(const uint8_t *data, size_t length) = 0;
  };

  explicit ServerSession(Link &link) : link_(link) {}

  void opened(const String &id, const String &secret);
  void received(const char *text, size_t length); // may block for some seconds while it looks up a city
  void tick();                                     // call often, at least every 50 ms while connected
  void closed();

  bool welcomed() const { return welcomed_; }
  bool refused() const { return refused_; } // the server does not know this clock: register again

private:
  void run(const protocol::Command &command);
  // These return false and a text for the user if it did not work.
  bool change(const protocol::SettingsChange &change, String &text);
  bool showMessage(const String &message, String &text);
  bool doAction(protocol::Action action, String &text);
  void reportSettings(bool always);
  void reportStatus();
  void sendScreen();

  Link &link_;
  bool welcomed_ = false;
  bool refused_ = false;
  bool watched_ = false;
  bool ringing_ = false;
  String reported_; // the last settings report
  unsigned long lastSettings_ = 0;
  unsigned long lastStatus_ = 0;
  unsigned long lastLook_ = 0;
  unsigned long lastScreen_ = 0;
  uint32_t sentScreen_ = 0;
};

#endif

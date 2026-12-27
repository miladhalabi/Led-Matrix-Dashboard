// The clock on a PC: the real display, alarm, azan, settings and server code, with a stand-in for the hardware.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <csignal>
#include <deque>
#include <display/display.h>
#include <display/pages.h>
#include <display/screenCopy.h>
#include <encoder/encoder.h>
#include <flashUtils/flashUtils.h>
#include <prayerTime/prayerTime.h>
#include <rtcClock/rtcClock.h>
#include <server/session.h>
#include <settings/settings.h>
#include <sys/stat.h>
#include <telegram/telegram.h>
#include <thread>
#include <time/time.h>
#include <unistd.h>
#include "log.h"
#include "webSocket.h"

// Belongs to parts of the firmware that are not simulated: Telegram and the knob.
bool ringSent = false;
SharedString scrolling;
SharedString otaProgressText;
volatile bool isOTAUpdating = false;
void handleEncoder() {}

namespace
{
  const char *const HELP =
      "The LED matrix clock on a PC.\n\n"
      "  --server <address>  connect to a Big Matrix server, such as http://127.0.0.1:3000\n"
      "  --state <file>      where the clock keeps its settings (default: .pio/simulator/state.txt)\n"
      "  --online            get the weather, prayer times and cities from the internet, like the real clock\n"
      "  --time <HH:MM[:SS]> start at this time instead of now\n"
      "  --log               also show the firmware's own log\n";

  const bool terminal = isatty(STDOUT_FILENO);
  std::mutex outputLock;
  std::deque<std::string> lines; // the latest, under the picture

  // The matrix in the terminal: every character is two dots, one above the other.
  void draw()
  {
    uint8_t columns[MATRIX_COLUMNS];
    screenCopy(columns);
    std::string out = "\x1b[H\r\n";
    for (int row = 0; row < 8; row += 2)
    {
      out += "   \x1b[48;5;233m ";
      for (int x = 0; x < MATRIX_COLUMNS; x++)
      {
        const auto color = [&](int y) { return columns[x] >> y & 1 ? "196" : "235"; };
        out += std::string("\x1b[38;5;") + color(row) + ";48;5;" + color(row + 1) + "m\xe2\x96\x80";
      }
      out += "\x1b[48;5;233m \x1b[0m\x1b[K\r\n";
    }
    out += "\x1b[K\r\n";
    std::lock_guard<std::mutex> guard(outputLock);
    for (const std::string &line : lines)
      out += "   " + line + "\x1b[K\r\n";
    out += "\x1b[J";
    fwrite(out.data(), 1, out.size(), stdout);
    fflush(stdout);
  }

  void leave(int)
  {
    const char normal[] = "\x1b[?25h\x1b[?7h\n";
    if (terminal && write(STDOUT_FILENO, normal, sizeof(normal) - 1) < 0)
      _exit(1);
    _exit(0);
  }

  void saveIdentity(const String &id, const String &secret)
  {
    Preferences prefs;
    prefs.begin("bigmatrix", false);
    prefs.putString("id", id);
    prefs.putString("secret", secret);
    prefs.end();
  }

  // Keeps the connection to the server. On the clock this will be a task of its own (step 5 of the plan).
  void serverTask(Address address)
  {
    struct Link : ServerSession::Link
    {
      WebSocket socket;
      void sendText(const String &text) override { socket.sendText(text.c_str()); }
      void sendBinary(const uint8_t *data, size_t length) override { socket.sendBinary(data, length); }
    } link;
    ServerSession session(link);

    Preferences prefs;
    prefs.begin("bigmatrix", true);
    String id = prefs.getString("id", ""), secret = prefs.getString("secret", "");
    prefs.end();

    unsigned long wait = 1000;
    for (;; delay(wait), wait = min(wait * 2, 30000UL))
    {
      if (id.length() == 0)
      {
        std::string answer;
        const int status = httpPost(address, "/api/device/register", protocol::REGISTRATION, answer);
        if (status != 200 || !protocol::parseRegistration(answer.data(), answer.size(), id, secret))
        {
          say(status ? "server: refused to register (" + std::to_string(status) + ")" : "server: cannot be reached");
          continue;
        }
        saveIdentity(id, secret);
        say("server: registered as a new clock");
      }
      if (!link.socket.open(address, "/ws/device"))
      {
        say("server: cannot be reached");
        continue;
      }
      session.opened(id, secret);
      bool welcomed = false;
      for (;;)
      {
        std::string message;
        const WebSocket::Got got = link.socket.receive(message, 20);
        if (got == WebSocket::Got::Closed)
          break;
        if (got == WebSocket::Got::Text)
        {
          const protocol::Command command = protocol::parse(message.data(), message.size());
          if (command.type == protocol::CommandType::Welcome)
            say(command.code.length() ? std::string("server: add this clock with the code ") + command.code.c_str() : "server: connected");
          session.received(message.data(), message.size());
        }
        if (session.welcomed() && !welcomed)
        {
          welcomed = true;
          wait = 1000;
        }
        session.tick();
      }
      session.closed();
      if (session.refused())
      {
        say("server: does not know this clock");
        id = secret = "";
        saveIdentity(id, secret);
      }
      else
      {
        say("server: connection lost");
      }
    }
  }

  int wrongUse(const std::string &problem)
  {
    fprintf(stderr, "%s\n\n%s", problem.c_str(), HELP);
    return 2;
  }
}

void say(const std::string &line)
{
  std::lock_guard<std::mutex> guard(outputLock);
  if (!terminal)
  {
    printf("%s\n", line.c_str());
    fflush(stdout);
    return;
  }
  lines.push_back(line);
  if (lines.size() > 10)
    lines.pop_front();
}

int main(int count, char **arguments)
{
  Address address;
  std::string state = ".pio/simulator/state.txt", start;
  for (int i = 1; i < count; i++)
  {
    const std::string option = arguments[i];
    const bool hasValue = i + 1 < count;
    if (option == "--help")
      return printf("%s", HELP), 0;
    else if (option == "--online")
      WiFi.online = true;
    else if (option == "--log")
      showSerial = true;
    else if (option == "--state" && hasValue)
      state = arguments[++i];
    else if (option == "--time" && hasValue)
      start = arguments[++i];
    else if (option == "--server" && hasValue)
    {
      if (!readAddress(arguments[++i], address))
        return wrongUse("Use an address such as http://127.0.0.1:3000. https is not supported here.");
    }
    else
      return wrongUse("I don't know \"" + option + "\", or its value is missing.");
  }

  if (state == ".pio/simulator/state.txt")
  {
    mkdir(".pio", 0755);
    mkdir(".pio/simulator", 0755);
  }
  Preferences::open(state);
  settings::load();
  rtcBegin();
  if (!start.empty())
  {
    int hour, minute, second = 0;
    if (sscanf(start.c_str(), "%d:%d:%d", &hour, &minute, &second) < 2 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
      return wrongUse("Use a time such as 06:59 or 06:59:50.");
    const uint32_t now = rtcNow().unixtime();
    rtcAdjust(DateTime(now - now % 86400 + hour * 3600 + minute * 60 + second));
  }

  // Without the internet there are no prayer times, so begin with an example.
  String saved[PRAYER_COUNT];
  loadStringArray("prayTimeArray", saved, PRAYER_COUNT);
  if (saved[0].length() == 0)
  {
    String example[PRAYER_COUNT] = {"05:10", "11:40", "14:20", "16:45", "18:05"};
    storeStringArray("prayTimeArray", example, PRAYER_COUNT);
  }

  // The same steps as setup() in src/main.cpp
  myDisplay.begin();
  myDisplay.displayClear();
  uint8_t *const glyphs[] = {customChar, customChar1, sunGlyph, cloudGlyph, rainGlyph, moonGlyph};
  for (int i = 0; i < 6; i++)
    myDisplay.addChar(i + 1, glyphs[i]);
  scrolling.set(settings::lastMessage());

  signal(SIGINT, leave);
  signal(SIGTERM, leave);
  if (terminal)
    printf("\x1b[2J\x1b[?25l\x1b[?7l");
  for (auto task : {handleDisplayTask, handleTimeTask, alarmRing, isPrayTime})
    std::thread(task, nullptr).detach();
  if (!address.host.empty())
    std::thread(serverTask, address).detach();
  else
    say("Not connected to a server. Use --server to connect.");

  for (;; delay(40))
  {
    if (terminal)
      draw();
  }
}

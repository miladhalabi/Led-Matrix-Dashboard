// What the clock's hardware does, on a PC. See stub/ for the declarations.
#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <SPI.h>
#include <WiFi.h>
#include <chrono>
#include <cstdarg>
#include <fstream>
#include <map>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include "log.h"

SerialPort Serial;
EspClass ESP;
SPIClass SPI;
WiFiClass WiFi;
bool showSerial = false;

// ---- time

unsigned long millis()
{
  static const auto start = std::chrono::steady_clock::now();
  return (unsigned long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

void delay(unsigned long ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// ---- serial port

void SerialPort::print(const String &text)
{
  static std::mutex lock;
  static std::string line;
  if (!showSerial)
    return;
  std::lock_guard<std::mutex> guard(lock);
  line += text.c_str();
  for (size_t end; (end = line.find('\n')) != std::string::npos; line.erase(0, end + 1))
    say("log: " + line.substr(0, end));
}

void SerialPort::printf(const char *format, ...)
{
  char text[1024];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof(text), format, arguments);
  va_end(arguments);
  print(text);
}

// ---- sound

void DFRobotDFPlayerMini::play(int track) { say("sound: plays track " + std::to_string(track)); }
void DFRobotDFPlayerMini::loop(int track) { say("sound: repeats track " + std::to_string(track)); }
void DFRobotDFPlayerMini::stop() { say("sound: stops"); }
void DFRobotDFPlayerMini::volume(int level) { say("sound: volume " + std::to_string(level)); }

// ---- flash memory

namespace
{
  std::mutex flashLock;
  std::map<std::string, std::string> flash;
  std::string flashFile;

  std::string escaped(const std::string &text)
  {
    std::string out;
    for (char c : text)
      out += c == '\n' ? "\\n" : c == '\\' ? "\\\\" : std::string(1, c);
    return out;
  }

  std::string unescaped(const std::string &text)
  {
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
    {
      if (text[i] != '\\' || i + 1 == text.size())
        out += text[i];
      else
        out += text[++i] == 'n' ? '\n' : text[i];
    }
    return out;
  }
}

void Preferences::open(const std::string &file)
{
  std::lock_guard<std::mutex> guard(flashLock);
  flashFile = file;
  std::ifstream in(file);
  for (std::string line; std::getline(in, line);)
  {
    const size_t equals = line.find('=');
    if (equals != std::string::npos)
      flash[line.substr(0, equals)] = unescaped(line.substr(equals + 1));
  }
}

String Preferences::getString(const char *key, const String &fallback)
{
  std::lock_guard<std::mutex> guard(flashLock);
  const auto found = flash.find(space_ + "/" + key);
  return found == flash.end() ? fallback : String(found->second);
}

void Preferences::putString(const char *key, const String &value)
{
  if (strlen(key) > 15)
  {
    fprintf(stderr, "The key \"%s\" is too long for the ESP32's flash\n", key);
    abort();
  }
  std::lock_guard<std::mutex> guard(flashLock);
  flash[space_ + "/" + key] = value.c_str();

  const std::string part = flashFile + ".part";
  std::ofstream out(part);
  for (const auto &entry : flash)
    out << entry.first << '=' << escaped(entry.second) << '\n';
  out.close();
  if (!out || rename(part.c_str(), flashFile.c_str()) != 0)
    say("Could not save to " + flashFile);
}

// ---- internet

int HTTPClient::GET()
{
  body_ = "";
  int ends[2];
  if (pipe(ends) != 0)
    return -1;
  const pid_t child = fork();
  if (child == 0)
  {
    dup2(ends[1], STDOUT_FILENO);
    close(ends[0]);
    close(ends[1]);
    execlp("curl", "curl", "-sf", "--max-time", "10", "--max-filesize", "1000000", "--", url_.c_str(), (char *)nullptr);
    _exit(127);
  }
  close(ends[1]);
  std::string text;
  char part[4096];
  for (ssize_t n; (n = read(ends[0], part, sizeof(part))) > 0;)
    text.append(part, (size_t)n);
  close(ends[0]);
  int result = -1;
  if (child < 0 || waitpid(child, &result, 0) < 0 || result != 0)
    return -1;
  body_ = String(text);
  return HTTP_CODE_OK;
}

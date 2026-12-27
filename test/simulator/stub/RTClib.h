#pragma once
#include <cstdint>
#include <ctime>

class DateTime
{
public:
  DateTime(uint32_t unixtime = 946684800)
  {
    const time_t seconds = unixtime;
    gmtime_r(&seconds, &t_);
  }
  int year() const { return t_.tm_year + 1900; }
  int month() const { return t_.tm_mon + 1; }
  int day() const { return t_.tm_mday; }
  int hour() const { return t_.tm_hour; }
  int minute() const { return t_.tm_min; }
  int second() const { return t_.tm_sec; }
  uint32_t unixtime() const
  {
    std::tm copy = t_;
    return (uint32_t)timegm(&copy);
  }

private:
  std::tm t_{};
};

/** The clock chip: the time of the PC, plus the difference made by setting it. */
class RTC_DS3231
{
public:
  bool begin() { return true; }
  DateTime now() const { return DateTime(pcTime() + offset_); }
  void adjust(const DateTime &time) { offset_ = time.unixtime() - pcTime(); }

private:
  static uint32_t pcTime() // the local time as if it were UTC, like the chip
  {
    const time_t now = time(nullptr);
    std::tm local;
    localtime_r(&now, &local);
    return (uint32_t)timegm(&local);
  }
  uint32_t offset_ = 0;
};

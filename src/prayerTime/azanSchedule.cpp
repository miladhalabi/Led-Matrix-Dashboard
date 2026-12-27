#include "azanSchedule.h"
#include <parsers/parsers.h>

// A longer gap means the clock was changed, not that the caller was busy: do not catch up on it.
static const uint32_t MAX_CATCH_UP_MINUTES = 5;
static const uint32_t MINUTES_PER_DAY = 24 * 60;

bool prayerTimesValid(const String times[], int count)
{
  int hour, minute;
  for (int i = 0; i < count; i++)
  {
    if (!parseTime24(times[i], hour, minute))
      return false;
  }
  return true;
}

bool nextPrayer(int minuteOfDay, const String times[], int count, int &index, int &minutesLeft)
{
  bool found = false;
  for (int i = 0; i < count; i++)
  {
    int hour, minute;
    if (!parseTime24(times[i], hour, minute))
      continue;
    const int left = (hour * 60 + minute - minuteOfDay + (int)MINUTES_PER_DAY) % (int)MINUTES_PER_DAY;
    if (!found || left < minutesLeft)
    {
      found = true;
      index = i;
      minutesLeft = left;
    }
  }
  return found;
}

bool AzanSchedule::due(uint32_t minuteNow, const String times[], int count)
{
  // The same minute again, or set back a little (a clock correction): these minutes were looked at already
  if (minuteNow <= lastMinute_ && lastMinute_ - minuteNow <= MAX_CATCH_UP_MINUTES)
    return false;

  const bool catchUp = minuteNow > lastMinute_ && minuteNow - lastMinute_ <= MAX_CATCH_UP_MINUTES;
  const uint32_t first = catchUp ? lastMinute_ + 1 : minuteNow;
  lastMinute_ = minuteNow;

  for (int i = 0; i < count; i++)
  {
    int hour, minute;
    if (!parseTime24(times[i], hour, minute))
      continue;
    for (uint32_t m = first; m <= minuteNow; m++)
    {
      if (m % MINUTES_PER_DAY == (uint32_t)(hour * 60 + minute))
        return true;
    }
  }
  return false;
}

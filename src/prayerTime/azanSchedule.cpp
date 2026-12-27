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

bool AzanSchedule::due(uint32_t minuteNow, const String times[], int count)
{
  if (minuteNow == lastMinute_)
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

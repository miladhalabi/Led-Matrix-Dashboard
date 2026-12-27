#ifndef _azanSchedule
#define _azanSchedule

#include <Arduino.h>

/** True when every entry is a real time like "04:35". An error reply gives "null" or empty text instead. */
bool prayerTimesValid(const String times[], int count);

/**
 * Decides when the azan is due. Call due() regularly with the current minute.
 * It looks at every minute since the previous call, so a prayer is neither missed when the caller was
 * busy for a while (a slow download) nor reported twice.
 */
class AzanSchedule
{
public:
  /** `minuteNow` counts minutes since 1970 (unixtime / 60). Times that are not valid are ignored. */
  bool due(uint32_t minuteNow, const String times[], int count);

private:
  uint32_t lastMinute_ = 0; // 0 = not called yet
};

#endif

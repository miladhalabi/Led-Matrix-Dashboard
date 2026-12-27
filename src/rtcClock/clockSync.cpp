#include "clockSync.h"
#include <Arduino.h>
#include <esp_sntp.h>
#include <time.h>
#include <settings/settings.h>
#include "rtcClock.h"

namespace
{
  // The internet time is refreshed every hour. Without a refresh for this long, the clock chip is the
  // more accurate of the two, so it is left alone.
  const unsigned long TRUST_MS = 3UL * 3600UL * 1000UL;
  const long TOLERANCE_SECONDS = 2;

  volatile bool received = false;
  volatile unsigned long receivedAt = 0;

  void onTimeReceived(struct timeval *)
  {
    receivedAt = millis();
    received = true;
  }
}

void clockSyncBegin()
{
  sntp_set_time_sync_notification_cb(onTimeReceived);
  configTime(0, 0, "pool.ntp.org"); // the system clock runs on UTC
}

bool clockSyncWorking()
{
  const Settings cfg = settings::get();
  return cfg.clockSync && cfg.utcOffset != UTC_OFFSET_UNKNOWN && received && millis() - receivedAt < TRUST_MS;
}

void clockSyncUpdate()
{
  if (!clockSyncWorking())
    return;
  const uint32_t local = (uint32_t)(time(nullptr) + settings::get().utcOffset);
  const long error = (long)(int32_t)(rtcNow().unixtime() - local);
  if (labs(error) < TOLERANCE_SECONDS)
    return;
  rtcAdjust(DateTime(local));
  Serial.printf("Clock corrected, it was off by %ld seconds\n", error);
}

#ifndef _PrayerTime    // Put these two lines at the top of your file.
#define _PrayerTime    // (Use a suitable name, usually based on the file name.)

#include <Arduino.h>   // Include Arduino core header to use the String class

const int PRAYER_COUNT = 5;
extern const char *const PRAYER_NAMES[PRAYER_COUNT]; // Fajr, Dhuhr, Asr, Maghrib, Isha

struct PrayerTimes
{
  String at[PRAYER_COUNT]; // "04:35"; empty while unknown
};

PrayerTimes prayerTimes();   // a copy of today's times, safe from any task
void requestPrayerRefresh(); // download prayer times and weather again, after the city or method changed

void isPrayTime(void *parameter);

extern bool AzanNow;

#endif

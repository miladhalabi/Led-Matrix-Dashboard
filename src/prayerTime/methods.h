#ifndef _prayerMethods
#define _prayerMethods

#include <Arduino.h>

/** The ways to calculate prayer times that the Aladhan API offers, with its numbers. */
struct PrayerMethod
{
  uint8_t id;
  bool button; // offered as a Telegram button; the others only with "method <number>"
  const char *name;
};

const PrayerMethod PRAYER_METHODS[] = {
    {8, true, "Gulf Region"},
    {4, true, "Umm Al-Qura, Makkah"},
    {5, true, "Egypt"},
    {3, true, "Muslim World League"},
    {23, true, "Jordan"},
    {9, true, "Kuwait"},
    {10, true, "Qatar"},
    {1, true, "Karachi"},
    {13, true, "Turkey"},
    {2, true, "North America (ISNA)"},
    {0, false, "Shia Ithna-Ashari, Qum"},
    {7, false, "Tehran"},
    {11, false, "Singapore"},
    {12, false, "France (UOIF)"},
    {14, false, "Russia"},
    {15, false, "Moonsighting Committee"},
    {16, false, "Dubai"},
    {17, false, "Malaysia (JAKIM)"},
    {18, false, "Tunisia"},
    {19, false, "Algeria"},
    {20, false, "Indonesia"},
    {21, false, "Morocco"},
    {22, false, "Portugal"},
};

/** nullptr if there is no method with this number. */
inline const char *prayerMethodName(int id)
{
  for (const PrayerMethod &method : PRAYER_METHODS)
  {
    if (method.id == id)
      return method.name;
  }
  return nullptr;
}

#endif

#include <Arduino.h>

String formatTime12Hour(int hour, int minute, bool &isPM)
{
  isPM = (hour >= 12);
  if (hour > 12)
    hour -= 12;
  if (hour == 0)
    hour = 12;
  char timeString[6];
  sprintf(timeString, "%d:%02d", hour, minute);
  return String(timeString);
}

String formatTime24(int minuteOfDay)
{
  char text[12];
  snprintf(text, sizeof(text), "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60);
  return String(text);
}

String formatDuration(int minutes)
{
  if (minutes < 60)
    return String(minutes) + "m";
  return String(minutes / 60) + "h " + String(minutes % 60) + "m";
}

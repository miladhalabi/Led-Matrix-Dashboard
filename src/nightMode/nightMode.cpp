#include "nightMode.h"
#include <ctype.h>
#include <parsers/parsers.h>

bool inNight(int minuteOfDay, int start, int end)
{
  if (start <= end)
    return minuteOfDay >= start && minuteOfDay < end;
  return minuteOfDay >= start || minuteOfDay < end;
}

bool parseNightHours(const String &text, int &start, int &end, int &level)
{
  // Split into words of digits and colons, so any kind of dash or spacing between them is fine
  String words[3];
  int count = 0;
  bool inWord = false;
  for (unsigned int i = 0; i < text.length(); i++)
  {
    const char c = text[i];
    if (isalpha((unsigned char)c) && (unsigned char)c < 128)
      return false; // "10:00pm": only 24-hour times are understood
    if (isdigit((unsigned char)c) || c == ':')
    {
      if (!inWord && ++count > 3)
        return false;
      inWord = true;
      words[count - 1] += c;
    }
    else
    {
      inWord = false;
    }
  }

  int startHour, startMinute, endHour, endMinute;
  if (count < 2 || !parseTime24(words[0], startHour, startMinute) || !parseTime24(words[1], endHour, endMinute))
    return false;
  const int newStart = startHour * 60 + startMinute;
  const int newEnd = endHour * 60 + endMinute;
  if (newStart == newEnd)
    return false;
  if (count == 3)
  {
    if (words[2].length() != 1 || words[2][0] < '0' || words[2][0] > '8')
      return false;
    level = words[2][0] - '0';
  }
  start = newStart;
  end = newEnd;
  return true;
}

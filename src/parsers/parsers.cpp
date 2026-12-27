#include <Arduino.h>
#include <ctype.h>
#include <new>
#include "parsers.h"

String removeStartWord(const String &input , String wordToRemove)
{
  String result = input;
  if (result.startsWith(wordToRemove))
  {
    result.remove(0, wordToRemove.length());
    result.trim();
    if (result.startsWith(","))
    {
      result.remove(0, 1);
    }
  }
  return result;
}

// Longest animation we accept (width x frames bytes). The built-in ones are well under 200.
static const long MAX_SPRITE_BYTES = 512;

static int hexValue(char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

bool parseSpriteData(const String &input, uint8_t *&output, uint8_t &frames, uint8_t &width)
{
  delete[] output; // the previous animation; without this every call leaked its buffer
  output = nullptr;

  const String text = removeStartWord(input, "anim");
  const char *ptr = text.c_str();
  char *end = nullptr;

  const long newFrames = strtol(ptr, &end, 10);
  if (end == ptr || (*end != ',' && *end != ' '))
    return false;
  ptr = end + 1;

  const long newWidth = strtol(ptr, &end, 10);
  if (end == ptr || (*end != ',' && *end != ' '))
    return false;
  ptr = end + 1;

  if (newWidth < 1 || newFrames < 1 || newWidth * newFrames > MAX_SPRITE_BYTES)
    return false;

  const size_t size = (size_t)(newWidth * newFrames);
  uint8_t *data = new (std::nothrow) uint8_t[size];
  if (!data)
    return false;

  for (size_t i = 0; i < size; i++)
  {
    while (*ptr == ' ' || *ptr == ',')
      ptr++;
    const int high = hexValue(ptr[0]);
    const int low = high < 0 ? -1 : hexValue(ptr[1]); // never reads past the end of the text
    if (high < 0 || low < 0)
    {
      delete[] data; // malformed or too short
      return false;
    }
    data[i] = (uint8_t)((high << 4) | low);
    ptr += 2;
  }

  output = data;
  frames = (uint8_t)newFrames;
  width = (uint8_t)newWidth;
  return true;
}

bool isFrames(const String &text)
{
  return text.startsWith("frames,") && isdigit((unsigned char)text[7]);
}

static int base64Value(char c)
{
  if (c >= 'A' && c <= 'Z')
    return c - 'A';
  if (c >= 'a' && c <= 'z')
    return c - 'a' + 26;
  if (c >= '0' && c <= '9')
    return c - '0' + 52;
  return c == '+' ? 62 : c == '/' ? 63 : -1;
}

bool parseFrames(const String &input, uint8_t output[MAX_FRAMES * FRAME_COLUMNS], uint8_t &count, uint8_t &perSecond)
{
  if (!isFrames(input))
    return false;
  char *end = nullptr;
  const long newCount = strtol(input.c_str() + 7, &end, 10);
  if (*end != ',' || newCount < 1 || newCount > MAX_FRAMES || !isdigit((unsigned char)end[1]))
    return false;
  const long newSpeed = strtol(end + 1, &end, 10);
  if (*end != ',' || newSpeed < 1 || newSpeed > 20)
    return false;

  // Check all of it first, so that a damaged text does not leave half an animation behind.
  const char *data = end + 1;
  const size_t size = (size_t)newCount * FRAME_COLUMNS, letters = (size * 4 + 2) / 3;
  for (size_t i = 0; i < letters; i++)
  {
    if (base64Value(data[i]) < 0) // also the end of a text that is too short
      return false;
  }
  for (const char *rest = data + letters; *rest; rest++)
  {
    if (*rest != '=')
      return false;
  }

  uint32_t bits = 0;
  int held = 0;
  size_t written = 0;
  for (size_t i = 0; i < letters && written < size; i++)
  {
    bits = (bits << 6) | (uint32_t)base64Value(data[i]);
    held += 6;
    if (held >= 8)
    {
      held -= 8;
      output[written++] = (uint8_t)(bits >> held);
    }
  }
  count = (uint8_t)newCount;
  perSecond = (uint8_t)newSpeed;
  return true;
}

bool parseTime(String time, int &hour, int &minute, String &isAmPm)
 {
  int firstColonIndex = time.indexOf(':');
  int secondColonIndex = time.indexOf(':', firstColonIndex + 1);

  if (firstColonIndex == -1 || secondColonIndex == -1) {
    return false;
  }

  hour = time.substring(0, firstColonIndex).toInt();
  minute = time.substring(firstColonIndex + 1, secondColonIndex).toInt();
  isAmPm = time.substring(secondColonIndex + 1);
  isAmPm.trim();
  isAmPm.toUpperCase();
  if (hour < 1 || hour > 12 || minute < 0 || minute > 59) {
    return false;
  }
  if (!(isAmPm.equalsIgnoreCase("AM") || isAmPm.equalsIgnoreCase("PM"))) {
    return false;
  }
  return true;
}

bool parseTime24(String time, int &hour, int &minute)
{
  const int colon = time.indexOf(':');
  if (colon < 1 || colon > 2 || !isdigit((unsigned char)time[0]) || !isdigit((unsigned char)time[colon - 1]))
    return false;
  if (!isdigit((unsigned char)time[colon + 1]) || !isdigit((unsigned char)time[colon + 2]))
    return false;
  if (time[colon + 3] != 0 && time[colon + 3] != ' ')
    return false;

  const int newHour = time.substring(0, colon).toInt();
  const int newMinute = time.substring(colon + 1, colon + 3).toInt();
  if (newHour > 23 || newMinute > 59)
    return false;
  hour = newHour;
  minute = newMinute;
  return true;
}

bool parseDate(String date, int &year, int &month, int &day)
{

  int firstSlash = date.indexOf('/');
  int secondSlash = date.indexOf('/', firstSlash + 1);
  
  if (firstSlash == -1 || secondSlash == -1 || secondSlash <= firstSlash) {
    return false; 
  }

  year = date.substring(0, firstSlash).toInt();
  month = date.substring(firstSlash + 1, secondSlash).toInt();
  day = date.substring(secondSlash + 1).toInt();

  if (year < 1000 || year > 9999 || month < 1 || month > 12 || day < 1 || day > 31) {
    return false;
  }
  int daysInMonth[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  if (day > daysInMonth[month - 1]) {
    return false;
  }

  return true;
}


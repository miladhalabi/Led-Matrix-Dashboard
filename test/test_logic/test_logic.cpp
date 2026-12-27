#include <Arduino.h>
#include <unity.h>
#include <encoder/knob.h>
#include <prayerTime/azanSchedule.h>
#include <nightMode/nightMode.h>
#include <arabic/arabicBanner.h>
#include <arabic/arabicFont.h>
#include <ArduinoJson.h>
#include <server/protocol.h>
#include <parsers/parsers.h>

// Pure-logic modules under test (see src/).
int nat(int number);
String longToString(long number);
void convertTo24Hour(int hour12, int minute, const String &period, int &hour24, int &minute24);
void convertTo12Hour(int hour24, int &hour12, bool &isPM);
String formatTime12Hour(int hour, int minute, bool &isPM);
String removeStartWord(const String &input, String wordToRemove);
bool parseTime(String time, int &hour, int &minute, String &isAmPm);
bool parseTime24(String time, int &hour, int &minute);
bool parseSpriteData(const String &input, uint8_t *&output, uint8_t &frames, uint8_t &width);
String firstWord(const String &text);
bool isSha256(const String &text);
String toHex(const uint8_t *bytes, size_t length);
String urlEncode(const String &text);
String formatTime24(int minuteOfDay);
String formatDuration(int minutes);
bool parseDate(String date, int &year, int &month, int &day);

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------- converters
void test_nat_flips_zero_and_one()
{
  TEST_ASSERT_EQUAL(1, nat(0));
  TEST_ASSERT_EQUAL(0, nat(1));
  TEST_ASSERT_EQUAL(0, nat(7));
}

void test_longToString()
{
  TEST_ASSERT_EQUAL_STRING("42", longToString(42).c_str());
  TEST_ASSERT_EQUAL_STRING("-5", longToString(-5).c_str());
}

static void to24(int h, int m, const char *period, int expectH, int expectM)
{
  int h24 = -1, m24 = -1;
  convertTo24Hour(h, m, period, h24, m24);
  TEST_ASSERT_EQUAL(expectH, h24);
  TEST_ASSERT_EQUAL(expectM, m24);
}

void test_convertTo24Hour()
{
  to24(12, 30, "AM", 0, 30);  // midnight hour
  to24(12, 0, "PM", 12, 0);   // noon
  to24(1, 15, "PM", 13, 15);
  to24(11, 59, "PM", 23, 59);
  to24(11, 59, "AM", 11, 59);
  to24(1, 0, "AM", 1, 0);
}

void test_convertTo12Hour_round_trips()
{
  int hour12 = 0;
  bool pm = true;
  convertTo12Hour(0, hour12, pm); // midnight
  TEST_ASSERT_EQUAL(12, hour12);
  TEST_ASSERT_FALSE(pm);
  convertTo12Hour(12, hour12, pm); // noon
  TEST_ASSERT_EQUAL(12, hour12);
  TEST_ASSERT_TRUE(pm);
  for (int hour = 0; hour < 24; hour++)
  {
    convertTo12Hour(hour, hour12, pm);
    to24(hour12, 30, pm ? "PM" : "AM", hour, 30);
  }
}

// ---------------------------------------------------------------- formaters
static void formatsAs(int hour, int minute, const char *expected, bool expectPm)
{
  bool pm = !expectPm;
  TEST_ASSERT_EQUAL_STRING(expected, formatTime12Hour(hour, minute, pm).c_str());
  TEST_ASSERT_EQUAL(expectPm, pm);
}

void test_formatTime12Hour()
{
  formatsAs(0, 5, "12:05", false);
  formatsAs(9, 0, "9:00", false);
  formatsAs(12, 0, "12:00", true);
  formatsAs(13, 7, "1:07", true);
  formatsAs(23, 59, "11:59", true);
}

// ---------------------------------------------------------------- parsers
void test_removeStartWord()
{
  TEST_ASSERT_EQUAL_STRING("07:00:am", removeStartWord("alarm,07:00:am", "alarm").c_str());
  TEST_ASSERT_EQUAL_STRING("on", removeStartWord("alarm on", "alarm").c_str());
  TEST_ASSERT_EQUAL_STRING("hello", removeStartWord("hello", "alarm").c_str());
}

void test_parseTime_accepts_12_hour_times()
{
  int h = 0, m = 0;
  String period;
  TEST_ASSERT_TRUE(parseTime("07:30:am", h, m, period));
  TEST_ASSERT_EQUAL(7, h);
  TEST_ASSERT_EQUAL(30, m);
  TEST_ASSERT_EQUAL_STRING("AM", period.c_str());
  TEST_ASSERT_TRUE(parseTime("12:00:PM", h, m, period));
  TEST_ASSERT_EQUAL_STRING("PM", period.c_str());
}

void test_parseTime_rejects_bad_input()
{
  int h = 0, m = 0;
  String period;
  TEST_ASSERT_FALSE(parseTime("13:00:pm", h, m, period)); // hour out of range
  TEST_ASSERT_FALSE(parseTime("0:30:am", h, m, period));
  TEST_ASSERT_FALSE(parseTime("7:60:am", h, m, period));  // minute out of range
  TEST_ASSERT_FALSE(parseTime("7:30", h, m, period));     // no AM/PM
  TEST_ASSERT_FALSE(parseTime("7:30:xx", h, m, period));
}

void test_parseTime24()
{
  int h = 0, m = 0;
  parseTime24("04:35", h, m);
  TEST_ASSERT_EQUAL(4, h);
  TEST_ASSERT_EQUAL(35, m);
  parseTime24("23:59", h, m);
  TEST_ASSERT_EQUAL(23, h);
  TEST_ASSERT_EQUAL(59, m);
}

void test_parseTime24_rejects_what_is_not_a_time()
{
  int h = 7, m = 8;
  TEST_ASSERT_TRUE(parseTime24("04:35 (EEST)", h, m));
  TEST_ASSERT_EQUAL(4, h);
  TEST_ASSERT_EQUAL(35, m);
  for (const char *bad : {"", "null", ":", "12", "24:00", "12:60", "12:5", "12:345", "-1:30", "x1:30"})
    TEST_ASSERT_FALSE_MESSAGE(parseTime24(bad, h, m), bad);
  TEST_ASSERT_EQUAL(4, h); // left alone
}

void test_parseDate()
{
  int y = 0, mo = 0, d = 0;
  TEST_ASSERT_TRUE(parseDate("2025/08/22", y, mo, d));
  TEST_ASSERT_EQUAL(2025, y);
  TEST_ASSERT_EQUAL(8, mo);
  TEST_ASSERT_EQUAL(22, d);
  TEST_ASSERT_FALSE(parseDate("2025/02/30", y, mo, d));
  TEST_ASSERT_FALSE(parseDate("2025/13/01", y, mo, d));
  TEST_ASSERT_FALSE(parseDate("2025/2", y, mo, d));
  TEST_ASSERT_FALSE(parseDate("999/01/01", y, mo, d));
}

// ---------------------------------------------------------------- animations
void test_parseSpriteData_reads_frames_width_and_bytes()
{
  uint8_t *data = nullptr;
  uint8_t frames = 0, width = 0;
  // 2 frames of 3 columns each: "anim,<frames>,<width>,<bytes>"
  TEST_ASSERT_TRUE(parseSpriteData("anim,2,3,01,0a 0B,ff0c 7e", data, frames, width));
  TEST_ASSERT_EQUAL(2, frames);
  TEST_ASSERT_EQUAL(3, width);
  TEST_ASSERT_NOT_NULL(data);
  TEST_ASSERT_EQUAL_HEX8(0x01, data[0]);
  TEST_ASSERT_EQUAL_HEX8(0x0A, data[1]);
  TEST_ASSERT_EQUAL_HEX8(0x0B, data[2]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, data[3]);
  TEST_ASSERT_EQUAL_HEX8(0x0C, data[4]);
  TEST_ASSERT_EQUAL_HEX8(0x7E, data[5]);
  delete[] data;
}

void test_parseSpriteData_replaces_the_previous_animation()
{
  uint8_t *data = nullptr;
  uint8_t frames = 0, width = 0;
  TEST_ASSERT_TRUE(parseSpriteData("anim,1,1,aa", data, frames, width));
  TEST_ASSERT_TRUE(parseSpriteData("anim,2,1,bb,cc", data, frames, width)); // frees the first array
  TEST_ASSERT_EQUAL(2, frames);
  TEST_ASSERT_EQUAL(1, width);
  TEST_ASSERT_EQUAL_HEX8(0xCC, data[1]);
  delete[] data;
}

void test_parseSpriteData_rejects_bad_input()
{
  uint8_t *data = nullptr;
  uint8_t frames = 0, width = 0;
  TEST_ASSERT_FALSE(parseSpriteData("anim,2,2,01,02", data, frames, width));    // too little data
  TEST_ASSERT_FALSE(parseSpriteData("anim,1,1,zz", data, frames, width));       // not hex
  TEST_ASSERT_FALSE(parseSpriteData("anim,1,1,a", data, frames, width));        // half a byte
  TEST_ASSERT_FALSE(parseSpriteData("anim,0,4,00", data, frames, width));       // empty
  TEST_ASSERT_FALSE(parseSpriteData("anim,255,255,00", data, frames, width));   // too large
  TEST_ASSERT_FALSE(parseSpriteData("anim,x,2,00", data, frames, width));
  TEST_ASSERT_FALSE(parseSpriteData("anim", data, frames, width));
  TEST_ASSERT_NULL(data);
}

static String framesText(int count, const char *perSecond, const String &letters)
{
  return String("frames,") + String(count) + "," + perSecond + "," + letters;
}
static String repeated(const char *text, int times)
{
  String out;
  for (int i = 0; i < times; i++)
    out += text;
  return out;
}

void test_parseFrames_reads_whole_pictures()
{
  uint8_t data[MAX_FRAMES * FRAME_COLUMNS] = {0};
  uint8_t count = 0, perSecond = 0;
  // 32 bytes: 01 02 03 ten times, then ff 80
  const String one = repeated("AQID", 10) + "/4A=";
  TEST_ASSERT_TRUE(parseFrames(framesText(1, "8", one), data, count, perSecond));
  TEST_ASSERT_EQUAL(1, count);
  TEST_ASSERT_EQUAL(8, perSecond);
  TEST_ASSERT_EQUAL_HEX8(0x01, data[0]);
  TEST_ASSERT_EQUAL_HEX8(0x03, data[29]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, data[30]);
  TEST_ASSERT_EQUAL_HEX8(0x80, data[31]);

  const String longest = framesText(24, "20", repeated("////", 256));
  TEST_ASSERT_TRUE(longest.length() <= protocol::MAX_MESSAGE_BYTES);
  TEST_ASSERT_TRUE(parseFrames(longest, data, count, perSecond));
  TEST_ASSERT_EQUAL(24, count);
  TEST_ASSERT_EQUAL_HEX8(0xFF, data[MAX_FRAMES * FRAME_COLUMNS - 1]);
}

void test_parseFrames_refuses_damaged_text()
{
  uint8_t data[MAX_FRAMES * FRAME_COLUMNS];
  memset(data, 0x55, sizeof(data));
  uint8_t count = 7, perSecond = 7;
  const String one = repeated("AQID", 10) + "/4A=";
  const String bad[] = {
      framesText(2, "8", one),                             // too short
      framesText(1, "8", one + "AQID"),                    // too long
      framesText(1, "8", repeated("AQID", 10) + "/*A="),   // not base64
      framesText(0, "8", one), framesText(25, "8", repeated("AQID", 267)),
      framesText(1, "0", one), framesText(1, "21", one), framesText(1, "", one), framesText(1, "-8", one),
      String("frames,1"), String("frames,1,"), String("frames,1,8"), String("frames,1,8,"), String("frames,"), String("")};
  for (const String &text : bad)
    TEST_ASSERT_FALSE_MESSAGE(parseFrames(text, data, count, perSecond), text.c_str());
  TEST_ASSERT_EQUAL(7, count);
  TEST_ASSERT_EQUAL_HEX8(0x55, data[0]);
  TEST_ASSERT_FALSE(isFrames("frames, and other words")); // a normal message
  TEST_ASSERT_TRUE(isFrames("frames,1,8,"));
}

// ---------------------------------------------------------------- azan
static const String PRAYERS[5] = {"04:35", "13:00", "15:40", "18:05", "19:30"};
static const uint32_t MIDNIGHT = 20000UL * 24 * 60; // some day, in minutes since 1970
static uint32_t at(int hour, int minute) { return MIDNIGHT + hour * 60 + minute; }

void test_azan_is_due_once_per_prayer()
{
  AzanSchedule schedule;
  int count = 0;
  for (uint32_t minute = at(0, 0); minute < at(24, 0); minute++)
    for (int look = 0; look < 3; look++) // asked several times a minute
      count += schedule.due(minute, PRAYERS, 5);
  TEST_ASSERT_EQUAL(5, count);
}

void test_azan_is_not_missed_after_a_short_gap()
{
  AzanSchedule schedule;
  TEST_ASSERT_FALSE(schedule.due(at(12, 58), PRAYERS, 5));
  TEST_ASSERT_TRUE(schedule.due(at(13, 1), PRAYERS, 5));
  TEST_ASSERT_FALSE(schedule.due(at(13, 1), PRAYERS, 5));
}

void test_azan_does_not_catch_up_when_the_clock_is_changed()
{
  AzanSchedule schedule;
  TEST_ASSERT_FALSE(schedule.due(at(12, 0), PRAYERS, 5));
  TEST_ASSERT_FALSE(schedule.due(at(14, 0), PRAYERS, 5));  // forward, over a prayer
  TEST_ASSERT_FALSE(schedule.due(at(12, 59), PRAYERS, 5)); // back
  TEST_ASSERT_TRUE(schedule.due(at(13, 0), PRAYERS, 5));
}

void test_azan_ignores_missing_times()
{
  const String missing[5] = {"", "null", "", "null", ""};
  TEST_ASSERT_FALSE(prayerTimesValid(missing, 5));
  TEST_ASSERT_TRUE(prayerTimesValid(PRAYERS, 5));
  AzanSchedule schedule;
  schedule.due(at(-1, 59), missing, 5);
  TEST_ASSERT_FALSE(schedule.due(at(0, 0), missing, 5)); // used to count as midnight
}

void test_azan_does_not_repeat_when_the_clock_is_corrected()
{
  AzanSchedule schedule;
  TEST_ASSERT_FALSE(schedule.due(at(12, 59), PRAYERS, 5));
  TEST_ASSERT_TRUE(schedule.due(at(13, 0), PRAYERS, 5));
  TEST_ASSERT_FALSE(schedule.due(at(12, 59), PRAYERS, 5)); // set back a few seconds
  TEST_ASSERT_FALSE(schedule.due(at(13, 0), PRAYERS, 5));
  TEST_ASSERT_FALSE(schedule.due(at(13, 1), PRAYERS, 5));
}

static void nextIs(int hour, int minute, int expectIndex, int expectLeft)
{
  int index = -1, left = -1;
  TEST_ASSERT_TRUE(nextPrayer(hour * 60 + minute, PRAYERS, 5, index, left));
  TEST_ASSERT_EQUAL(expectIndex, index);
  TEST_ASSERT_EQUAL(expectLeft, left);
}

void test_nextPrayer()
{
  nextIs(0, 0, 0, 4 * 60 + 35);
  nextIs(14, 20, 2, 80);
  nextIs(13, 0, 1, 0);             // right now
  nextIs(13, 1, 2, 2 * 60 + 39);
  nextIs(20, 0, 0, 8 * 60 + 35);   // tomorrow's Fajr
  const String missing[5] = {"", "null", "", "null", ""};
  int index, left;
  TEST_ASSERT_FALSE(nextPrayer(600, missing, 5, index, left));
}

void test_time_texts()
{
  TEST_ASSERT_EQUAL_STRING("00:05", formatTime24(5).c_str());
  TEST_ASSERT_EQUAL_STRING("15:40", formatTime24(940).c_str());
  TEST_ASSERT_EQUAL_STRING("45m", formatDuration(45).c_str());
  TEST_ASSERT_EQUAL_STRING("1h 0m", formatDuration(60).c_str());
  TEST_ASSERT_EQUAL_STRING("1h 20m", formatDuration(80).c_str());
}

// ---------------------------------------------------------------- night mode
void test_inNight()
{
  TEST_ASSERT_TRUE(inNight(22 * 60, 22 * 60, 6 * 60)); // across midnight
  TEST_ASSERT_TRUE(inNight(0, 22 * 60, 6 * 60));
  TEST_ASSERT_FALSE(inNight(6 * 60, 22 * 60, 6 * 60));
  TEST_ASSERT_FALSE(inNight(12 * 60, 22 * 60, 6 * 60));
  TEST_ASSERT_TRUE(inNight(2 * 60, 60, 6 * 60)); // within one day
  TEST_ASSERT_FALSE(inNight(23 * 60, 60, 6 * 60));
}

void test_parseNightHours()
{
  int start = -1, end = -1, level = 5;
  TEST_ASSERT_TRUE(parseNightHours("22:00-06:30", start, end, level));
  TEST_ASSERT_EQUAL(1320, start);
  TEST_ASSERT_EQUAL(390, end);
  TEST_ASSERT_EQUAL(5, level);
  TEST_ASSERT_TRUE(parseNightHours("23:15 \xE2\x80\x93 7:00 2", start, end, level)); // a typographic dash
  TEST_ASSERT_EQUAL(1395, start);
  TEST_ASSERT_EQUAL(420, end);
  TEST_ASSERT_EQUAL(2, level);
  for (const char *bad : {"", "22:00", "22:00-22:00", "22-06", "10:00pm-6:00am", "22:00-06:00 9", "22:00-06:00 1 2", "25:00-06:00"})
    TEST_ASSERT_FALSE_MESSAGE(parseNightHours(bad, start, end, level), bad);
  TEST_ASSERT_EQUAL(1395, start); // left alone
}

// ---------------------------------------------------------------- knob
void test_knob_keeps_a_value_that_is_not_turned()
{
  TEST_ASSERT_EQUAL(12, turnNumber(12, 0, 1, 12));
  TEST_ASSERT_EQUAL(0, turnNumber(0, 0, 0, 59));
  TEST_ASSERT_TRUE(turnSwitch(true, 0));
  TEST_ASSERT_FALSE(turnSwitch(false, 0));
}

void test_knob_turns_and_stops_at_the_ends()
{
  TEST_ASSERT_EQUAL(7, turnNumber(5, 2, 0, 59));
  TEST_ASSERT_EQUAL(0, turnNumber(2, -5, 0, 59));
  TEST_ASSERT_EQUAL(59, turnNumber(58, 9, 0, 59));
  TEST_ASSERT_TRUE(turnSwitch(false, 1));
  TEST_ASSERT_TRUE(turnSwitch(false, -1));
  TEST_ASSERT_FALSE(turnSwitch(false, 2));
}

// ---------------------------------------------------------------- text helpers
void test_firstWord()
{
  TEST_ASSERT_EQUAL_STRING("alarm", firstWord("alarm,07:00:am").c_str());
  TEST_ASSERT_EQUAL_STRING("alarm", firstWord("alarm on").c_str());
  TEST_ASSERT_EQUAL_STRING("ring", firstWord("ring").c_str());
  TEST_ASSERT_EQUAL_STRING("", firstWord("").c_str());
  TEST_ASSERT_EQUAL_STRING("", firstWord(" leading space").c_str());
}

void test_isSha256()
{
  TEST_ASSERT_TRUE(isSha256("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
  TEST_ASSERT_TRUE(isSha256("E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855"));
  TEST_ASSERT_FALSE(isSha256("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85"));   // 63
  TEST_ASSERT_FALSE(isSha256("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b8555")); // 65
  TEST_ASSERT_FALSE(isSha256("g3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));  // not hex
  TEST_ASSERT_FALSE(isSha256(""));
}

void test_toHex()
{
  const uint8_t bytes[] = {0x00, 0xAB, 0xFF, 0x10};
  TEST_ASSERT_EQUAL_STRING("00abff10", toHex(bytes, sizeof(bytes)).c_str());
  TEST_ASSERT_EQUAL_STRING("", toHex(bytes, 0).c_str());
}

void test_urlEncode()
{
  TEST_ASSERT_EQUAL_STRING("New%20York", urlEncode("New York").c_str());
  TEST_ASSERT_EQUAL_STRING("a%26b%3dc", urlEncode("a&b=c").c_str());
  TEST_ASSERT_EQUAL_STRING("%c3%a9", urlEncode("\xC3\xA9").c_str());
}

// ---------------------------------------------------------------- Arabic
// The layout as text, from left to right: letters by their last two hex digits and form (i, f, b, m =
// isolated, final, initial (beginning), medial), everything else as it is.
static std::string layout(const char *text, bool expectRightToLeft)
{
  bool rightToLeft = !expectRightToLeft;
  std::string out;
  for (const VisualChar &c : layoutText(text, rightToLeft))
  {
    char buffer[8];
    if (c.code < 128)
      snprintf(buffer, sizeof(buffer), "%c", (char)c.code);
    else
      snprintf(buffer, sizeof(buffer), "%02X%c", c.code & 0xFF, "ifbm"[c.form]);
    out += buffer;
  }
  TEST_ASSERT_EQUAL(expectRightToLeft, rightToLeft);
  return out;
}

void test_hasArabic()
{
  TEST_ASSERT_TRUE(hasArabic("مرحبا"));
  TEST_ASSERT_TRUE(hasArabic("ok ٣"));
  TEST_ASSERT_FALSE(hasArabic("hello"));
  TEST_ASSERT_FALSE(hasArabic("caf\xC3\xA9 \xF0\x9F\x98\x80"));
  TEST_ASSERT_FALSE(hasArabic("\xD9")); // cut off in the middle of a letter
  TEST_ASSERT_FALSE(hasArabic(""));
}

void test_arabic_letters_join()
{
  TEST_ASSERT_EQUAL_STRING("28f28m28b", layout("ببب", true).c_str());
  TEST_ASSERT_EQUAL_STRING("28i27f28b", layout("باب", true).c_str()); // alef does not join to the next letter
  TEST_ASSERT_EQUAL_STRING("28i 28i", layout("ب ب", true).c_str());
  TEST_ASSERT_EQUAL_STRING("28f28b", layout("بَبُ", true).c_str());      // vowel marks are left out
  TEST_ASSERT_EQUAL_STRING("FBi", layout("لا", true).c_str());        // lam-alef is one letter
  TEST_ASSERT_EQUAL_STRING("45iFBf33b", layout("سلام", true).c_str());
}

void test_arabic_keeps_numbers_and_latin_readable()
{
  TEST_ASSERT_EQUAL_STRING("4:30 28f28b", layout("بب 4:30", true).c_str());
  TEST_ASSERT_EQUAL_STRING("28i Zoom 2 28i", layout("ب Zoom 2 ب", true).c_str());
  TEST_ASSERT_EQUAL_STRING("Hi 28f2Ab!", layout("Hi تب!", false).c_str());
  TEST_ASSERT_EQUAL_STRING("(28i) 28i", layout("ب (ب)", true).c_str()); // brackets still open and close
  TEST_ASSERT_EQUAL_STRING("Hi (26) 28f2Ab!", layout("Hi تب (26)!", false).c_str()); // and stay together
}

void test_every_arabic_letter_can_be_drawn()
{
  for (int c = 0x0621; c <= 0x064A; c++)
  {
    if (c >= 0x063B && c <= 0x063F)
      continue; // not used in Arabic
    // alone, and between two letters that join to it
    char letter[3] = {(char)(0xC0 | (c >> 6)), (char)(0x80 | (c & 0x3F)), 0};
    const String alone = letter;
    const String text = alone + " " + "ب" + alone + "ب";
    bool rightToLeft;
    for (const VisualChar &v : layoutText(text, rightToLeft))
    {
      std::vector<uint8_t> columns;
      if (v.code != ' ')
        TEST_ASSERT_TRUE_MESSAGE(drawArabicLetter(v, columns) && columns.size() > 0, letter);
    }
  }
}

void test_joined_letters_touch_on_the_line()
{
  const uint8_t LINE = 1 << 5;
  bool rightToLeft;
  const std::vector<VisualChar> word = layoutText("بتثجحخسشصضطظعغفقكلمنهيئبا", rightToLeft);
  for (size_t i = 0; i + 1 < word.size(); i++)
  {
    TEST_ASSERT_TRUE(areJoined(word[i], word[i + 1]));
    std::vector<uint8_t> left, right;
    TEST_ASSERT_TRUE(drawArabicLetter(word[i], left) && drawArabicLetter(word[i + 1], right));
    TEST_ASSERT_TRUE(left.back() & LINE);
    TEST_ASSERT_TRUE(right.front() & LINE);
  }
}

void test_banner_direction()
{
  Banner banner;
  banner.columns = {1, 2, 3};
  banner.rightToLeft = true; // comes in on the left, its right end first
  TEST_ASSERT_EQUAL(3, banner.at(1, 0, 32));
  TEST_ASSERT_EQUAL(1, banner.at(3, 0, 32));
  TEST_ASSERT_EQUAL(3, banner.at(3, 2, 32));
  banner.rightToLeft = false; // comes in on the right, its left end first
  TEST_ASSERT_EQUAL(1, banner.at(1, 31, 32));
  TEST_ASSERT_EQUAL(3, banner.at(3, 31, 32));
  for (int x = 0; x < 32; x++)
    TEST_ASSERT_EQUAL(0, banner.at(banner.steps(32), x, 32)); // gone at the end
}

// ---------------------------------------------------------------- server messages
static protocol::Command parsed(const String &text) { return protocol::parse(text.c_str(), text.length()); }

void test_server_welcome_and_refused()
{
  using protocol::CommandType;
  TEST_ASSERT_TRUE(parsed("{\"type\":\"refused\"}").type == CommandType::Refused);
  TEST_ASSERT_TRUE(parsed("{\"type\":\"look\"}").type == CommandType::Look);

  protocol::Command command = parsed("{\"type\":\"welcome\"}");
  TEST_ASSERT_TRUE(command.type == CommandType::Welcome);
  TEST_ASSERT_EQUAL_STRING("", command.code.c_str());
  command = parsed("{\"type\":\"welcome\",\"code\":\"K7F2QM\"}");
  TEST_ASSERT_TRUE(command.type == CommandType::Welcome);
  TEST_ASSERT_EQUAL_STRING("K7F2QM", command.code.c_str());
  for (const char *code : {"\"abc\"", "\"123456789\"", "\"K7F-2Q\"", "123456", "null"})
    TEST_ASSERT_EQUAL_STRING("", parsed(String("{\"type\":\"welcome\",\"code\":") + code + "}").code.c_str());
}

void test_server_set()
{
  typedef protocol::SettingsChange Change;
  const Change all = parsed("{\"type\":\"set\",\"settings\":{\"alarm\":\"07:30\",\"alarmOn\":true,\"azanOn\":false,\"volume\":12,"
                            "\"music\":3,\"brightness\":8,\"clockSync\":true,\"nightOn\":true,\"nightStart\":\"22:15\",\"nightEnd\":\"05:00\","
                            "\"nightBrightness\":0,\"method\":5,\"city\":\"Tripoli, Lebanon\"}}").change;
  TEST_ASSERT_EQUAL_HEX16(0x1FFF, all.fields);
  TEST_ASSERT_EQUAL(7 * 60 + 30, all.alarm);
  TEST_ASSERT_TRUE(all.alarmOn);
  TEST_ASSERT_FALSE(all.azanOn);
  TEST_ASSERT_EQUAL(12, all.volume);
  TEST_ASSERT_EQUAL(3, all.music);
  TEST_ASSERT_EQUAL(8, all.brightness);
  TEST_ASSERT_TRUE(all.clockSync);
  TEST_ASSERT_TRUE(all.nightOn);
  TEST_ASSERT_EQUAL(22 * 60 + 15, all.nightStart);
  TEST_ASSERT_EQUAL(5 * 60, all.nightEnd);
  TEST_ASSERT_EQUAL(0, all.nightBrightness);
  TEST_ASSERT_EQUAL(5, all.method);
  TEST_ASSERT_EQUAL_STRING("Tripoli, Lebanon", all.city.c_str());

  const Change one = parsed("{\"type\":\"set\",\"settings\":{\"volume\":0}}").change;
  TEST_ASSERT_EQUAL(Change::VOLUME, one.fields);
  TEST_ASSERT_EQUAL(0, one.volume);

  // A value of the wrong kind is left out; the good ones still count
  const Change mixed = parsed("{\"type\":\"set\",\"settings\":{\"alarm\":\"25:00\",\"alarmOn\":1,\"volume\":\"9\",\"music\":99999999999,"
                              "\"nightStart\":600,\"city\":7,\"other\":1,\"brightness\":2}}").change;
  TEST_ASSERT_EQUAL(Change::BRIGHTNESS, mixed.fields);
}

void test_server_message_and_actions()
{
  using protocol::CommandType;
  protocol::Command command = parsed("{\"type\":\"message\",\"text\":\" \u0645\u0631\u062d\u0628\u0627\\nHi\\u0001 \"}");
  TEST_ASSERT_TRUE(command.type == CommandType::Message);
  TEST_ASSERT_EQUAL_STRING("\u0645\u0631\u062d\u0628\u0627 Hi", command.text.c_str());
  TEST_ASSERT_TRUE(parsed("{\"type\":\"message\",\"text\":\"\"}").type == CommandType::Message); // clears it

  TEST_ASSERT_EQUAL_UINT32(0, command.number);
  TEST_ASSERT_EQUAL_UINT32(12, parsed("{\"type\":\"message\",\"text\":\"a\",\"n\":12}").number);
  TEST_ASSERT_EQUAL_UINT32(13, parsed("{\"type\":\"dance\",\"n\":13}").number); // so it can say that it does not know this
  TEST_ASSERT_EQUAL_UINT32(0, parsed("{\"type\":\"look\",\"n\":-1}").number);
  command = parsed("{\"type\":\"do\",\"action\":\"stop\"}");
  TEST_ASSERT_TRUE(command.type == CommandType::Do && command.action == protocol::Action::Stop);
  command = parsed("{\"type\":\"do\",\"action\":\"ring\"}");
  TEST_ASSERT_TRUE(command.type == CommandType::Do && command.action == protocol::Action::Ring);
  command = parsed("{\"type\":\"do\",\"action\":\"prayer\"}");
  TEST_ASSERT_TRUE(command.type == CommandType::Do && command.action == protocol::Action::Prayer);
}

void test_server_update()
{
  const String hash = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  const protocol::Command command = parsed("{\"type\":\"update\",\"version\":\"0.5.1\",\"size\":1200000,\"sha256\":\"" + hash + "\",\"signature\":\"MEUC\"}");
  TEST_ASSERT_TRUE(command.type == protocol::CommandType::Update);
  TEST_ASSERT_EQUAL_STRING("0.5.1", command.update.version.c_str());
  TEST_ASSERT_EQUAL_UINT32(1200000, command.update.size);
  TEST_ASSERT_EQUAL_STRING(hash.c_str(), command.update.sha256.c_str());
  TEST_ASSERT_EQUAL_STRING("MEUC", command.update.signature.c_str());
  for (const char *bad : {"\"size\":0,\"signature\":\"MEUC\"", "\"size\":-5,\"signature\":\"MEUC\"", "\"size\":100"})
    TEST_ASSERT_TRUE(parsed(String("{\"type\":\"update\",\"version\":\"0.5.1\",\"sha256\":\"") + hash + "\"," + bad + "}").type == protocol::CommandType::Unknown);
}

void test_server_damaged_messages_are_ignored()
{
  for (const char *text : {"", " ", "{", "[]", "null", "7", "\"look\"", "{\"type\":7}", "{\"type\":\"state\",\"mode\":\"run\"}", "{\"type\":\"set\"}",
                           "{\"type\":\"set\",\"settings\":[1]}", "{\"type\":\"set\",\"settings\":{}}", "{\"type\":\"message\"}", "{\"type\":\"message\",\"text\":5}",
                           "{\"type\":\"do\"}", "{\"type\":\"do\",\"action\":\"format\"}", "{\"type\":\"update\"}"})
    TEST_ASSERT_TRUE_MESSAGE(parsed(text).type == protocol::CommandType::Unknown, text);

  std::string deep = "{\"type\":";
  deep += std::string(3000, '[');
  TEST_ASSERT_TRUE(parsed(deep).type == protocol::CommandType::Unknown);
  const std::string large = "{\"type\":\"message\",\"text\":\"" + std::string(protocol::MAX_INCOMING, 'a') + "\"}";
  TEST_ASSERT_TRUE(parsed(large).type == protocol::CommandType::Unknown);

  // Good messages with random damage. AddressSanitizer stops the test on any bad memory access.
  const std::string good[] = {"{\"type\":\"set\",\"settings\":{\"alarm\":\"07:30\",\"volume\":12,\"city\":\"Homs\"}}",
                              "{\"type\":\"message\",\"text\":\"\\u0645\\ud83d\\ude00 hi\"}", "{\"type\":\"welcome\",\"code\":\"K7F2QM\"}"};
  srand(1);
  for (int i = 0; i < 20000; i++)
  {
    std::string text = good[i % 3];
    for (int changes = rand() % 4; changes >= 0; changes--)
      text[rand() % text.size()] = (char)(rand() % 256);
    text.resize(rand() % (text.size() + 1));
    std::vector<char> exact(text.begin(), text.end()); // no zero at the end, like a network buffer
    protocol::parse(exact.data(), exact.size());
  }
}

void test_messages_to_the_server()
{
  DynamicJsonDocument doc(8192);
  Settings settings;
  settings.alarmHour = 6;
  settings.alarmMinute = 5;
  settings.nightEnabled = true;
  std::string text = "He said \"hi\" \\ \u0645\u0631\u062d\u0628\u0627 ";
  while (text.size() < protocol::MAX_MESSAGE_BYTES)
    text += '"';
  const String report = protocol::settingsReport(settings, text);
  TEST_ASSERT_LESS_THAN(4096, report.length()); // the server ignores longer ones
  TEST_ASSERT_FALSE(deserializeJson(doc, report));
  TEST_ASSERT_EQUAL_STRING("settings", doc["cmd"]);
  TEST_ASSERT_EQUAL_STRING("06:05", doc["alarm"]);
  TEST_ASSERT_EQUAL_STRING("22:00", doc["nightStart"]);
  TEST_ASSERT_TRUE(doc["nightOn"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("Damascus, Syria", doc["city"]);
  TEST_ASSERT_EQUAL_STRING(text.c_str(), doc["message"]);

  // What the clock reports can be sent back to it: both sides use the same names
  doc.remove("cmd");
  doc.remove("message");
  String fields;
  serializeJson(doc, fields);
  TEST_ASSERT_EQUAL_HEX16(0x1FFF, parsed("{\"type\":\"set\",\"settings\":" + fields + "}").change.fields);

  protocol::Status status;
  status.version = "0.5.0";
  status.ringing = true;
  status.time = "14:20";
  status.prayers[2] = "15:40";
  status.rssi = -61;
  TEST_ASSERT_FALSE(deserializeJson(doc, protocol::statusReport(status)));
  TEST_ASSERT_TRUE(doc["ringing"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("14:20", doc["time"]);
  TEST_ASSERT_EQUAL(5, doc["prayers"].size());
  TEST_ASSERT_EQUAL_STRING("15:40", doc["prayers"][2]);
  TEST_ASSERT_EQUAL(-61, doc["rssi"]);

  const String id = "0123abcd-0123-0123-0123-0123456789ab", secret(std::string(64, 'f'));
  TEST_ASSERT_FALSE(deserializeJson(doc, protocol::hello(id, secret, "0.4-39-g034b3ac-dirty")));
  TEST_ASSERT_EQUAL_STRING(id.c_str(), doc["id"]);
  TEST_ASSERT_EQUAL_STRING(secret.c_str(), doc["secret"]);
  TEST_ASSERT_EQUAL_STRING("0.4-39-g034b3ac-dirty", doc["version"]);
  TEST_ASSERT_EQUAL_STRING("{\"cmd\":\"answer\",\"n\":7,\"ok\":false,\"text\":\"No\"}", protocol::answer(7, false, "No").c_str());
  TEST_ASSERT_EQUAL_STRING("{\"cmd\":\"update\",\"failed\":\"old\"}", protocol::updateFailed("old").c_str());

  uint8_t columns[32], out[33];
  for (int i = 0; i < 32; i++)
    columns[i] = i + 100;
  protocol::screen(columns, out);
  TEST_ASSERT_EQUAL(3, out[0]);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(columns, out + 1, 32);
}

void test_registration()
{
  String id = "old", secret = "old";
  for (const char *text : {"", "{}", "{\"error\":\"Too many\"}", "{\"id\":\"a\"}", "{\"id\":1,\"secret\":2}", "<html>"})
    TEST_ASSERT_FALSE(protocol::parseRegistration(text, strlen(text), id, secret));
  TEST_ASSERT_EQUAL_STRING("old", id.c_str());
  const char *good = "{\"id\":\"a-b\",\"secret\":\"xyz\"}";
  TEST_ASSERT_TRUE(protocol::parseRegistration(good, strlen(good), id, secret));
  TEST_ASSERT_EQUAL_STRING("a-b", id.c_str());
  TEST_ASSERT_EQUAL_STRING("xyz", secret.c_str());
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_nat_flips_zero_and_one);
  RUN_TEST(test_longToString);
  RUN_TEST(test_convertTo24Hour);
  RUN_TEST(test_convertTo12Hour_round_trips);
  RUN_TEST(test_formatTime12Hour);
  RUN_TEST(test_removeStartWord);
  RUN_TEST(test_parseTime_accepts_12_hour_times);
  RUN_TEST(test_parseTime_rejects_bad_input);
  RUN_TEST(test_parseTime24);
  RUN_TEST(test_parseTime24_rejects_what_is_not_a_time);
  RUN_TEST(test_parseDate);
  RUN_TEST(test_parseSpriteData_reads_frames_width_and_bytes);
  RUN_TEST(test_parseSpriteData_replaces_the_previous_animation);
  RUN_TEST(test_parseSpriteData_rejects_bad_input);
  RUN_TEST(test_parseFrames_reads_whole_pictures);
  RUN_TEST(test_parseFrames_refuses_damaged_text);
  RUN_TEST(test_azan_is_due_once_per_prayer);
  RUN_TEST(test_azan_is_not_missed_after_a_short_gap);
  RUN_TEST(test_azan_does_not_catch_up_when_the_clock_is_changed);
  RUN_TEST(test_azan_ignores_missing_times);
  RUN_TEST(test_azan_does_not_repeat_when_the_clock_is_corrected);
  RUN_TEST(test_nextPrayer);
  RUN_TEST(test_time_texts);
  RUN_TEST(test_inNight);
  RUN_TEST(test_parseNightHours);
  RUN_TEST(test_knob_keeps_a_value_that_is_not_turned);
  RUN_TEST(test_knob_turns_and_stops_at_the_ends);
  RUN_TEST(test_firstWord);
  RUN_TEST(test_isSha256);
  RUN_TEST(test_toHex);
  RUN_TEST(test_urlEncode);
  RUN_TEST(test_hasArabic);
  RUN_TEST(test_arabic_letters_join);
  RUN_TEST(test_arabic_keeps_numbers_and_latin_readable);
  RUN_TEST(test_every_arabic_letter_can_be_drawn);
  RUN_TEST(test_joined_letters_touch_on_the_line);
  RUN_TEST(test_banner_direction);
  RUN_TEST(test_server_welcome_and_refused);
  RUN_TEST(test_server_set);
  RUN_TEST(test_server_message_and_actions);
  RUN_TEST(test_server_update);
  RUN_TEST(test_server_damaged_messages_are_ignored);
  RUN_TEST(test_messages_to_the_server);
  RUN_TEST(test_registration);
  return UNITY_END();
}

#ifndef _parsers    // Put these two lines at the top of your file.
#define _parsers    // (Use a suitable name, usually based on the file name.)

#include <Arduino.h>   // Include Arduino core header to use the String class

String removeStartWord(const String &input , String wordToRemove);
// Parses "anim,<frames>,<width>,<hex bytes>" into a new array held in `output`.
// A frame is <width> bytes, one per column, least significant bit = top row (MD_Parola's format).
// `output` must be nullptr or the result of an earlier call: that array is freed first.
// Returns false (output = nullptr) if the text is malformed, too short or too long.
bool parseSpriteData(const String &input, uint8_t *&output, uint8_t &frames, uint8_t &width);

// Animations that use the whole matrix: "frames,<count>,<per second>,<base64>". 24 of them fit into one message.
const int MAX_FRAMES = 24;
const int FRAME_COLUMNS = 32; // a frame is one byte per column from left to right, lowest bit = top row
bool isFrames(const String &text); // whether it is meant to be one, damaged or not
// Leaves everything alone and returns false if the text is damaged.
bool parseFrames(const String &input, uint8_t output[MAX_FRAMES * FRAME_COLUMNS], uint8_t &count, uint8_t &perSecond);

bool parseTime(String time, int &hour, int &minute, String &isAmPm);
bool parseDate(String date, int &year, int &month, int &day);
// "04:35" or "04:35 (EEST)". Returns false and leaves hour and minute alone if it is not a time.
bool parseTime24(String time, int &hour, int &minute);

#endif
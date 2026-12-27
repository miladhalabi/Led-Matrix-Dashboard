#ifndef _arabicText
#define _arabicText

#include <Arduino.h>
#include <vector>

/**
 * Turns a message with Arabic in it into the letters to draw, from left to right.
 * That takes two steps: every letter gets the shape that fits its neighbours, and the right-to-left
 * parts are put in display order (numbers and Latin words inside them keep their own direction).
 */

enum LetterForm : uint8_t
{
  FORM_ISOLATED,
  FORM_FINAL,   // joined to the letter before it (on its right)
  FORM_INITIAL, // joined to the letter after it (on its left)
  FORM_MEDIAL,  // joined on both sides
};

struct VisualChar
{
  uint16_t code; // Unicode; the lam-alef pairs use their own codes, LAM_ALEF and so on
  LetterForm form;
};

const uint16_t LAM_ALEF_MADDA = 0xFEF5;
const uint16_t LAM_ALEF_HAMZA_ABOVE = 0xFEF7;
const uint16_t LAM_ALEF_HAMZA_BELOW = 0xFEF9;
const uint16_t LAM_ALEF = 0xFEFB;

/** True if the UTF-8 text has at least one Arabic letter or digit. */
bool hasArabic(const String &text);

/** `rightToLeft` tells the direction of the whole text: that of its first letter. */
std::vector<VisualChar> layoutText(const String &text, bool &rightToLeft);

/** True if two neighbours, given from left to right, are joined and must be drawn without a gap. */
bool areJoined(const VisualChar &left, const VisualChar &right);

#endif

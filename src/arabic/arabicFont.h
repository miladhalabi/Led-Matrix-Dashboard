#ifndef _arabicFont
#define _arabicFont

#include <Arduino.h>
#include <vector>
#include "arabicText.h"

/**
 * Adds the columns of one Arabic letter, from left to right, to `columns` (lowest bit = top row).
 * Returns false if the font does not have it.
 */
bool drawArabicLetter(const VisualChar &letter, std::vector<uint8_t> &columns);

#endif

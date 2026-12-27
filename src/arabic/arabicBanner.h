#ifndef _arabicBanner
#define _arabicBanner

#include <Arduino.h>
#include <vector>

/** Puts the columns of a Latin character into `buffer` and returns how many there are. */
typedef uint8_t (*LatinFont)(uint16_t character, uint8_t size, uint8_t *buffer);

/** A whole message drawn as one long picture, and how it moves across the matrix. */
struct Banner
{
  std::vector<uint8_t> columns; // from left to right, lowest bit = top row
  bool rightToLeft = false;     // Arabic text moves to the right, so it is read from its beginning

  /** How many steps it takes to cross a display `width` columns wide, until it has left it. */
  int steps(int width) const { return (int)columns.size() + width; }

  /** What display column `x` (0 = left) shows at a step. */
  uint8_t at(int step, int x, int width) const;
};

Banner makeBanner(const String &text, LatinFont latin);

#endif

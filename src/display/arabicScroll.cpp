#include "arabicScroll.h"
#include <MD_Parola.h>
#include <arabic/arabicBanner.h>
#include "display.h"

namespace
{
  const unsigned long STEP_MS = 70; // slower than Latin text: Arabic letters are narrower, so more of them pass by

  Banner banner;
  bool active = false;
  int step = 0;
  unsigned long lastStep = 0;

  uint8_t latinFont(uint16_t character, uint8_t size, uint8_t *buffer)
  {
    return myDisplay.getGraphicObject()->getChar(character, size, buffer);
  }

  void draw(MD_MAX72XX &matrix)
  {
    const int width = matrix.getColumnCount();
    matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF); // send the whole picture at once
    for (int x = 0; x < width; x++)
      matrix.setColumn(width - 1 - x, banner.at(step, x, width)); // the matrix counts from the right
    matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
  }
}

void startArabicScroll(const String &text)
{
  banner = makeBanner(text, latinFont);
  step = 0;
  lastStep = millis();
  active = true;
}

bool arabicScrolling() { return active; }

void stopArabicScroll()
{
  active = false;
  banner = Banner(); // give the memory back
}

bool arabicScrollStep()
{
  if (!active || millis() - lastStep < STEP_MS)
    return false;
  lastStep = millis();

  MD_MAX72XX &matrix = *myDisplay.getGraphicObject();
  step++;
  draw(matrix);
  if (step < banner.steps(matrix.getColumnCount()))
    return false;
  stopArabicScroll();
  return true;
}

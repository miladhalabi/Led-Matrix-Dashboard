#include "framePlayer.h"
#include <MD_Parola.h>
#include <parsers/parsers.h>
#include "display.h"

namespace
{
  const unsigned long SHOW_MS = 6000; // short animations repeat until this long has passed

  uint8_t pictures[MAX_FRAMES * FRAME_COLUMNS];
  uint8_t count = 0;
  int step = 0;
  int steps = 0; // whole rounds, so an animation never stops in the middle
  unsigned long periodMs = 0;
  unsigned long lastStep = 0;
  bool active = false;

  void draw(const uint8_t *columns)
  {
    MD_MAX72XX &matrix = *myDisplay.getGraphicObject();
    const int width = matrix.getColumnCount();
    matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF); // send the whole picture at once
    for (int x = 0; x < width; x++)
      matrix.setColumn(width - 1 - x, x < FRAME_COLUMNS ? columns[x] : 0); // the matrix counts from the right
    matrix.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
  }
}

bool startFrames(const String &message)
{
  uint8_t perSecond = 0;
  if (!parseFrames(message, pictures, count, perSecond))
    return false;
  periodMs = 1000 / perSecond;
  const unsigned long roundMs = periodMs * count;
  steps = count * (int)((SHOW_MS + roundMs - 1) / roundMs);
  step = 0;
  active = true;
  return true;
}

bool framesPlaying() { return active; }

void stopFrames() { active = false; }

bool framesStep()
{
  if (!active || (step > 0 && millis() - lastStep < periodMs))
    return false;
  // Counting from when the frame was due keeps the speed right, although this is called only every 15 ms or so.
  const bool late = step == 0 || millis() - lastStep >= 2 * periodMs;
  lastStep = late ? millis() : lastStep + periodMs;

  if (step == steps)
  {
    active = false;
    myDisplay.displayClear();
    return true;
  }
  draw(pictures + (step % count) * FRAME_COLUMNS);
  step++;
  return false;
}

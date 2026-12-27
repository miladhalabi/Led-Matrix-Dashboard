#include "screenCopy.h"
#include <MD_Parola.h>
#include "display.h"

namespace
{
  uint8_t picture[MATRIX_COLUMNS];
  uint32_t version = 0;
  SemaphoreHandle_t lock = xSemaphoreCreateMutex();
}

void updateScreenCopy()
{
  uint8_t now[MATRIX_COLUMNS];
  MD_MAX72XX &matrix = *myDisplay.getGraphicObject();
  for (int x = 0; x < MATRIX_COLUMNS; x++)
    now[x] = matrix.getColumn(MATRIX_COLUMNS - 1 - x); // the matrix counts from the right
  if (version > 0 && memcmp(now, picture, sizeof(picture)) == 0)
    return; // only this task writes, so reading without the lock is fine

  xSemaphoreTake(lock, portMAX_DELAY);
  memcpy(picture, now, sizeof(picture));
  if (++version == 0)
    version = 1;
  xSemaphoreGive(lock);
}

uint32_t screenCopy(uint8_t columns[MATRIX_COLUMNS])
{
  xSemaphoreTake(lock, portMAX_DELAY);
  memcpy(columns, picture, sizeof(picture));
  const uint32_t copied = version;
  xSemaphoreGive(lock);
  return copied;
}

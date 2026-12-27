#ifndef _screenCopy
#define _screenCopy

#include <Arduino.h>

const int MATRIX_COLUMNS = 32;

/** Remembers what the matrix shows now. Only the task that draws may call it. */
void updateScreenCopy();

/**
 * Copies what the matrix showed last, from left to right, lowest bit = top row. Safe from any task.
 * Returns a number that changes with the picture; 0 before the first one.
 */
uint32_t screenCopy(uint8_t columns[MATRIX_COLUMNS]);

#endif

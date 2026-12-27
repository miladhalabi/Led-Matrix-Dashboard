#ifndef _arabicScroll
#define _arabicScroll

#include <Arduino.h>

// Scrolls a message with Arabic in it across the matrix, without the Parola library, which only knows
// left-to-right text. Display task only.

void startArabicScroll(const String &text);

bool arabicScrolling();
void stopArabicScroll(); // to show something else at once // a message is on its way

/** Moves the message on when it is time. Returns true once, when it has left the matrix. */
bool arabicScrollStep();

#endif

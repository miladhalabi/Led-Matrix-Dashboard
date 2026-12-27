#ifndef _pages
#define _pages

#include <Arduino.h>

/** Starts the next enabled page of the rotation on the matrix (message, date, ...). */
void showNextPage();

/** Shows a page ("message", "prayer") as soon as possible instead of when its turn comes. Safe from any task. */
void requestPage(const char *name);
bool pageRequested();

/** The code that adds this clock to a Big Matrix account. The matrix shows it until it is set to "". */
void setPairingCode(const String &code);

#endif

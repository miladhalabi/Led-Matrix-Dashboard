#ifndef _knob
#define _knob

// How turning the knob changes a value in the local menu. `turns` is how far it moved since the last
// look (negative = back). With turns == 0 the value stays as it is.

/** A number that stops at both ends of its range. */
int turnNumber(int value, int turns, int lowest, int highest);

/** An ON/OFF or AM/PM choice: every step flips it. */
bool turnSwitch(bool value, int turns);

#endif

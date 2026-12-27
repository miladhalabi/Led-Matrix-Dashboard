#include "knob.h"

int turnNumber(int value, int turns, int lowest, int highest)
{
  const int next = value + turns;
  if (next < lowest)
    return lowest;
  return next > highest ? highest : next;
}

bool turnSwitch(bool value, int turns)
{
  return turns % 2 != 0 ? !value : value;
}

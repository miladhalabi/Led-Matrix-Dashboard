#ifndef _clockSync
#define _clockSync

// Keeps the clock chip on internet time, in the local time of the chosen city.
// The time zone (utcOffset, including daylight saving) comes with the weather.

void clockSyncBegin();   // call once in setup()
void clockSyncUpdate();  // call regularly from one task: corrects the clock chip when it is off
bool clockSyncWorking(); // true while the internet sets the clock, so setting it by hand is pointless

#endif

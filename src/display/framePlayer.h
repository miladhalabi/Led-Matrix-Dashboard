#ifndef _framePlayer
#define _framePlayer

#include <Arduino.h>

// Plays animations that use the whole matrix, made in the studio of Big Matrix. Display task only.

/** Starts "frames,<count>,<per second>,<base64>". False if the text is damaged; nothing changes then. */
bool startFrames(const String &message);

bool framesPlaying();
void stopFrames(); // to show something else at once

/** Shows the next frame when it is time. Returns true once, when the animation has played long enough. */
bool framesStep();

#endif

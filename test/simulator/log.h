#pragma once
#include <string>

/** One line for the user: what the clock would do, or what happens with the server. Safe from any thread. */
void say(const std::string &line);

extern bool showSerial; // --log

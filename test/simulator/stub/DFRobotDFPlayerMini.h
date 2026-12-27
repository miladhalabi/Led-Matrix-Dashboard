#pragma once

/** The sound player. It only says what it would play. */
struct DFRobotDFPlayerMini
{
  void play(int track);
  void loop(int track);
  void stop();
  void volume(int level);
};

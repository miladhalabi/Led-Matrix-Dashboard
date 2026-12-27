#ifndef _network_turn
#define _network_turn

#include <Arduino.h>

extern bool fetchingAPI; // the bot pauses its polling while this is true

/**
 * Hold one of these while downloading: only one download runs at a time, to save memory.
 * A second task waits here for its turn.
 */
class NetworkTurn
{
public:
  NetworkTurn()
  {
    xSemaphoreTake(lock_, portMAX_DELAY);
    fetchingAPI = true;
  }
  ~NetworkTurn()
  {
    fetchingAPI = false;
    xSemaphoreGive(lock_);
  }
  NetworkTurn(const NetworkTurn &) = delete;
  NetworkTurn &operator=(const NetworkTurn &) = delete;

private:
  static SemaphoreHandle_t lock_;
};

#endif

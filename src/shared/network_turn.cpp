#include "network_turn.h"

bool fetchingAPI = false;
SemaphoreHandle_t NetworkTurn::lock_ = xSemaphoreCreateMutex();

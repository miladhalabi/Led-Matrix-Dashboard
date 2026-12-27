#pragma once
#include <Arduino.h>

struct SPISettings
{
  SPISettings(long, int, int) {}
};
struct SPIClass // the matrix library keeps its own copy of the picture, so nothing has to be sent
{
  void begin() {}
  void end() {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t value) { return value; }
};
extern SPIClass SPI;

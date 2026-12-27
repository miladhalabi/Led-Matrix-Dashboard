#pragma once
// The parts of Arduino and the ESP32 that the firmware uses, for a PC. Time runs at normal speed, and
// every firmware task is a thread, so locks and waiting behave as on the clock.

#include "../../support/Arduino.h"

#include <climits>
#include <cmath>
#include <ctime>
#include <mutex>

using std::max;
using std::min;
using std::round;

typedef bool boolean;
typedef uint8_t byte;

unsigned long millis();
void delay(unsigned long ms);
inline int digitalRead(int) { return 1; } // the knob is never pressed
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void shiftOut(int, int, int, int) {}
inline long random(long to) { return rand() % to; }
inline long random(long from, long to) { return from + rand() % (to - from); }
inline void configTime(long, int, const char *) {} // the PC has the right time

#define constrain(value, low, high) ((value) < (low) ? (low) : ((value) > (high) ? (high) : (value)))
#define bitRead(value, bit) (((value) >> (bit)) & 1)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define bitWrite(value, bit, on) ((on) ? bitSet(value, bit) : bitClear(value, bit))
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1
#define LSBFIRST 0
#define SPI_MODE0 0
#define PROGMEM
#define F(text) text
#define pgm_read_byte(address) (*(const uint8_t *)(address))
#define pgm_read_word(address) (*(const uint16_t *)(address))

struct Print
{
  virtual ~Print() {}
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t *data, size_t length)
  {
    size_t written = 0;
    while (length--)
      written += write(*data++);
    return written;
  }
  size_t print(const char *text) { return write((const uint8_t *)text, strlen(text)); }
  size_t print(const String &text) { return print(text.c_str()); }
};

// The firmware's own log. Shown only with --log.
struct SerialPort
{
  void print(const String &text);
  void println(const String &text) { print(text + "\n"); }
  void printf(const char *format, ...) __attribute__((format(printf, 2, 3)));
};
extern SerialPort Serial;

struct EspClass // there is no small memory to watch on a PC
{
  uint32_t getFreeHeap() { return 0; }
  uint32_t getMaxAllocHeap() { return 0; }
};
extern EspClass ESP;

// FreeRTOS
typedef std::mutex *SemaphoreHandle_t;
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return new std::mutex; }
inline void xSemaphoreTake(SemaphoreHandle_t lock, int) { lock->lock(); }
inline void xSemaphoreGive(SemaphoreHandle_t lock) { lock->unlock(); }
#define portMAX_DELAY 0
#define portTICK_PERIOD_MS 1
#define vTaskDelay(ticks) delay(ticks)

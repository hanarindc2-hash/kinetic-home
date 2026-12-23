#pragma once
#include <algorithm>
#include <stdint.h>

using std::min;
using std::max;
enum { LOW, HIGH, INPUT_PULLUP, OUTPUT };
extern int pins[40];
extern uint32_t tick;
inline uint32_t millis() { return tick; }
inline uint32_t micros() { return tick * 1000; }
inline void delayMicroseconds(int) {}
inline void pinMode(int, int) {}
inline int digitalRead(int pin) { return pins[pin]; }
inline void digitalWrite(int pin, int value) { pins[pin] = value; }
inline int analogRead(int) { return 500; }

struct MockSerial {
  const char *input = "";
  void begin(int) {}
  bool available() { return *input; }
  char read() { return *input++; }
  void println(const char *) {}
  void printf(const char *, ...) {}
};
extern MockSerial Serial;
inline void analogReadResolution(int) {}

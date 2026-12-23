#include "lock_brake.hpp"
#include <Arduino.h>

namespace RailBrake {
constexpr uint8_t PIN_RELEASE = 25;   // 외부 풀다운, HIGH일 때만 해제 요청
constexpr uint8_t PIN_LOCKED = 26;    // 체결 시 GND
constexpr uint8_t PIN_RELEASED = 27;  // 해제 시 GND

void setRelease(bool release) {
  digitalWrite(PIN_RELEASE, release ? HIGH : LOW);
}

void init() {
  pinMode(PIN_RELEASE, OUTPUT);
  setRelease(false);
  pinMode(PIN_LOCKED, INPUT_PULLUP);
  pinMode(PIN_RELEASED, INPUT_PULLUP);
}

void sample(RailModule &rail, uint32_t now) {
  bool locked = digitalRead(PIN_LOCKED) == LOW;
  bool released = digitalRead(PIN_RELEASED) == LOW;
  if (locked != rail.brake_locked || released != rail.brake_released) {
    rail.brake_since_ms = now;
    rail.brake_locked = locked;
    rail.brake_released = released;
  }
}
}  // namespace RailBrake

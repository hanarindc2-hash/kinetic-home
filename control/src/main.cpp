#include <Arduino.h>

#include "rail/rail_motion.hpp"

RailModule rail;

void setup() {
  Serial.begin(115200);
  RailMotion::init(rail);
}

void loop() {
  RailMotion::update(rail);
  RailMotion::readCommand(rail);
}

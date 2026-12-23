#include <Arduino.h>
#include "rail/rail_motion.hpp"

RailModule rail;

void setup() {
  Serial.begin(115200);
  RailMotion::init(rail);
}

void loop() {
  // update에서 접점과 정지 입력을 확인한 뒤 명령을 한 글자씩 처리한다.
  RailMotion::update(rail);
  RailMotion::readCommand(rail);
}

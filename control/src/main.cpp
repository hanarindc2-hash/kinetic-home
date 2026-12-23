#include <Arduino.h>

#include "rail_types.hpp"
#include "rail_config.hpp"

#include "rail_motion.hpp"
#include "rail_stop.hpp"
#include "rail_brake.hpp"
#include "rail_sensor.hpp"

RailModule rail;

void setup() {

    Serial.begin(115200);

    RailSensor::init();
    RailBrake::init();
    RailMotion::init();

}

void loop() {

    RailSensor::update(rail);

    RailStop::update(rail);

    RailMotion::update(rail);

    RailBrake::update(rail);

}
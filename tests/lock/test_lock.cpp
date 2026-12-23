// From repository root (Bash):
// g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -Itests/lock -Icontrol/src tests/lock/test_lock.cpp control/src/main.cpp control/src/{lock,rail}/*.cpp -o /tmp/kh_lock && /tmp/kh_lock
#include "Arduino.h"
#include "lock/lock_control.hpp"
#include <cassert>
#include <cstring>

int pins[40];
uint32_t tick;
MockSerial Serial;
extern RailModule rail;
void setup();
void loop();

static void command(const char *line) {
  Serial.input = line;
  while (Serial.available()) loop();
}

static void cycle(uint32_t time, bool locked, bool released) {
  tick = time;
  pins[26] = locked ? LOW : HIGH;
  pins[27] = released ? LOW : HIGH;
  loop();
}

int main() {
  pins[25] = HIGH;
  setup();
  assert(pins[25] == LOW && pins[23] == HIGH);
  cycle(0, true, false);
  cycle(29, true, false);
  assert(rail.state == Rail_Locking);
  cycle(30, true, false);
  assert(rail.state == Rail_Locked);
  command("MOVE 10\n");
  assert(rail.state == Rail_Unlocking && pins[25] == HIGH && pins[23] == LOW);
  cycle(31, false, true);
  cycle(45, false, false);
  cycle(46, false, true);
  cycle(75, false, true);
  assert(rail.state == Rail_Unlocking && rail.steps == 0);
  cycle(76, false, true);
  assert(rail.state == Rail_Moving);
  cycle(100, false, false);
  assert(rail.steps == 0 && rail.state == Rail_Fault && pins[25] == LOW);
  assert(!strcmp(rail.fault, "brake release lost"));
  command("RESET\n");
  assert(rail.state == Rail_Fault);
  cycle(101, true, false);
  command("RESET\n");
  assert(rail.state == Rail_Locking && !isfinite(rail.target_mm));
  cycle(131, true, false);
  assert(rail.state == Rail_Locked);
  cycle(132, true, true);
  assert(rail.state == Rail_Fault && !strcmp(rail.fault, "conflicting brake contacts"));

  cycle(133, true, false);
  command("RESET\n");
  cycle(163, true, false);
  command("MOVE 20\n");
  command("STOP\n");
  cycle(170, false, true);
  cycle(200, false, true);
  assert(rail.state == Rail_Verifying && rail.steps == 0);
  cycle(205, false, true);
  cycle(355, false, true);
  assert(rail.state == Rail_Locking && pins[25] == LOW && pins[23] == LOW);
  cycle(356, true, false);
  cycle(386, true, false);
  assert(rail.state == Rail_Locked && pins[23] == HIGH);
  cycle(387, false, false);
  assert(rail.state == Rail_Fault && !strcmp(rail.fault, "lock lost"));

  // Unsigned time differences must work across millis() wraparound.
  for (auto state : {Rail_Locking, Rail_Unlocking}) {
    RailModule r;
    r.state = state;
    r.brake_locked = state == Rail_Locking;
    r.brake_released = !r.brake_locked;
    uint32_t start = UINT32_MAX - 10;
    r.state_since_ms = r.brake_since_ms = start;
    assert(!LockControl::confirmed(r, start + 29));
    assert(LockControl::confirmed(r, start + 30));
    assert(!LockControl::fault(r, start + 999));
    assert(LockControl::fault(r, start + 1000));
    assert(!LockControl::confirmed(r, start + 1000));
  }
  for (auto state : {Rail_Moving, Rail_Decelerating, Rail_Verifying, Rail_Paused}) {
    RailModule r;
    r.state = state;
    assert(LockControl::requestRelease(state));
    assert(LockControl::fault(r, 0));
    r.brake_released = true;
    assert(!LockControl::fault(r, 0));
  }
}

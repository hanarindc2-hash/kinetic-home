#include "lock_control.hpp"

namespace LockControl {
bool requestRelease(RailState state) {
  return state == Rail_Unlocking || state == Rail_Moving ||
         state == Rail_Decelerating || state == Rail_Verifying || state == Rail_Paused;
}

const char *fault(const RailModule &rail, uint32_t now) {
  if (rail.brake_locked && rail.brake_released) return "conflicting brake contacts";
  switch (rail.state) {
    case Rail_Locked:
      return rail.brake_locked ? nullptr : "lock lost";
    case Rail_Locking:
    case Rail_Unlocking:
      if (now - rail.state_since_ms >= BRAKE_TIMEOUT_MS)
        return rail.state == Rail_Locking ? "lock timeout" : "unlock timeout";
      return nullptr;
    case Rail_Moving:
    case Rail_Decelerating:
    case Rail_Verifying:
    case Rail_Paused:
      return rail.brake_released ? nullptr : "brake release lost";
    case Rail_Fault:
      return nullptr;  // 최초 고장 사유는 RESET까지 유지한다.
  }
  return "invalid rail state";
}

bool confirmed(const RailModule &rail, uint32_t now) {
  // 명령 전부터 들어온 신호만으로 즉시 전환하지 않는다.
  uint32_t elapsed = now - rail.state_since_ms;
  if (elapsed < BRAKE_STABLE_MS || elapsed >= BRAKE_TIMEOUT_MS ||
      now - rail.brake_since_ms < BRAKE_STABLE_MS ||
      rail.brake_locked == rail.brake_released) return false;
  return (rail.state == Rail_Locking && rail.brake_locked) ||
         (rail.state == Rail_Unlocking && rail.brake_released);
}
}  // namespace LockControl

#include "rail_stop.hpp"
#include "rail_motion.hpp"
#include <Arduino.h>

namespace RailStop {

// 실험용 초기값. 실제 센서 잡음과 부하에 맞춰 보정한다.
constexpr float STATIONARY_TOLERANCE_MM = 0.25f;
constexpr uint32_t STATIONARY_MS = 150;
constexpr uint32_t VERIFY_TIMEOUT_MS = 1000;
constexpr uint32_t MAX_PAUSE_MS = 30000;

static void requestStop(RailModule &rail) {
  if (rail.state == Rail_Unlocking) {
    // 해제 접점이 안정되더라도 첫 STEP을 내보내지 않는다.
    rail.stop_on_unlock = true;
    return;
  }
  if (rail.state != Rail_Moving) return;

  // v² / 2a 만큼만 남겨 기존 STEP 계획의 감속 구간을 사용한다.
  float speed = rail.velocity_mm_per_s;
  float distance = speed * speed / (2.0f * ACCEL_MM_S2);
  long braking_steps = max(1L, lroundf(distance * STEPS_PER_MM));
  rail.total_steps = min(rail.total_steps, rail.steps + braking_steps);
  RailMotion::enterState(rail, Rail_Decelerating);
}

void pause(RailModule &rail) {
  if (!isfinite(rail.target_mm) ||
      (rail.state != Rail_Unlocking && rail.state != Rail_Moving)) {
    Serial.println("ERR no move to pause");
    return;
  }
  requestStop(rail);
  Serial.println("PAUSE requested");
}

void stop(RailModule &rail) {
  // 감속 또는 정지 확인 중에도 취소가 우선이며, 타이머는 다시 시작하지 않는다.
  rail.target_mm = NAN;
  if (rail.state == Rail_Paused) RailMotion::enterState(rail, Rail_Locking);
  else requestStop(rail);
  Serial.println("STOP requested");
}

void beginVerification(RailModule &rail) {
  rail.start_mm = rail.position_mm;
  rail.stationary_mm = NAN;
  rail.stationary_since_ms = rail.position_sample_ms;
  RailMotion::enterState(rail, Rail_Verifying);
}

void update(RailModule &rail) {
  uint32_t elapsed = millis() - rail.state_since_ms;
  if (rail.state == Rail_Paused) {
    if (fabsf(rail.position_mm - rail.stationary_mm) > TOLERANCE_MM) {
      return RailMotion::fail(rail, "drift while paused");
    }
    if (elapsed >= MAX_PAUSE_MS) {
      Serial.println("pause timeout");
      stop(rail);
    }
    return;
  }
  if (rail.state != Rail_Verifying) return;
  if (elapsed >= VERIFY_TIMEOUT_MS) return RailMotion::fail(rail, "stop timeout");
  if (fabsf(rail.position_mm - rail.start_mm) > MAX_TRACKING_ERROR_MM) {
    return RailMotion::fail(rail, "drift during stop");
  }

  // 마지막 STEP 이후에 취득한 위치부터 일정 시간 같은 범위에 머물러야 한다.
  if (rail.position_sample_ms == rail.stationary_since_ms) return;
  if (!isfinite(rail.stationary_mm) ||
      fabsf(rail.position_mm - rail.stationary_mm) > STATIONARY_TOLERANCE_MM) {
    rail.stationary_mm = rail.position_mm;
    rail.stationary_since_ms = rail.position_sample_ms;
    return;
  }
  if (rail.position_sample_ms - rail.stationary_since_ms < STATIONARY_MS) return;
  RailMotion::enterState(rail, isfinite(rail.target_mm) ? Rail_Paused : Rail_Locking);
}

void resume(RailModule &rail) {
  if (rail.state != Rail_Paused || !isfinite(rail.target_mm)) {
    Serial.println("ERR no paused move");
    return;
  }
  RailMotion::checkInputs(rail, true);
  update(rail);
  if (rail.state != Rail_Paused) return;
  if (millis() - rail.brake_since_ms < BRAKE_STABLE_MS ||
      rail.target_mm < 0 || rail.target_mm > TRAVEL_MM ||
      !isfinite(rail.speed_limit) || rail.speed_limit <= 0 || rail.speed_limit > MAX_SPEED_MM_S) {
    return RailMotion::fail(rail, "invalid resume conditions");
  }
  RailMotion::startMoving(rail);
}

}  // namespace RailStop

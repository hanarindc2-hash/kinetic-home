#pragma once

#include <stdint.h>
#include <math.h>

constexpr float TRAVEL_MM = 100.0f;
constexpr int ADC_ZERO = 500;         // 0 mm에서 읽은 12비트 ADC 값
constexpr int ADC_END = 3500;         // TRAVEL_MM에서 읽은 값
constexpr float STEPS_PER_MM = 80.0f; // 200 steps/rev × 16 microsteps / 40 mm
constexpr float DEFAULT_MASS_KG = 5.0f;
constexpr float MAX_SPEED_MM_S = 50.0f;
constexpr float ACCEL_MM_S2 = 120.0f;
constexpr float TOLERANCE_MM = 1.0f;
constexpr float MAX_TRACKING_ERROR_MM = 2.0f;
constexpr uint32_t BRAKE_STABLE_MS = 30;
constexpr uint32_t BRAKE_TIMEOUT_MS = 1000;
constexpr uint32_t MOVE_TIMEOUT_MS = 12000;
static_assert(ADC_END != ADC_ZERO && TRAVEL_MM > 0, "Check position calibration");
static_assert(STEPS_PER_MM * TOLERANCE_MM >= 1 && ACCEL_MM_S2 > 0 && MAX_SPEED_MM_S > 0,
              "Check motion settings");

enum RailState { Rail_Locked, Rail_Unlocking, Rail_Moving, Rail_Decelerating,
                 Rail_Verifying, Rail_Paused, Rail_Locking, Rail_Fault };

struct RailModule {
  RailState state = Rail_Locking;  // 부팅 시 실제 체결 확인부터 시작
  uint32_t state_since_ms = 0;
  bool brake_locked = false;
  bool brake_released = false;
  uint32_t brake_since_ms = 0;
  uint32_t position_sample_ms = 0;
  float position_adc = 0;
  float position_mm = NAN;
  float target_mm = NAN;           // 요청이 없거나 취소됨
  float speed_limit = 0;
  float velocity_mm_per_s = 0;     // 측정 속도가 아닌 STEP 명령 속도
  float start_mm = 0;
  int direction = 1;
  long total_steps = 0;
  long steps = 0;
  uint32_t last_step_us = 0;
  uint32_t interval_us = 0;
  bool stop_on_unlock = false;
  float stationary_mm = NAN;
  uint32_t stationary_since_ms = 0;
  const char *fault = nullptr;
};

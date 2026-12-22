/*
 * ESP32 Dev Module 수평 레일 실험. control에서 pio run으로 빌드한다.
 * 시리얼 모니터는 pio device monitor --baud 115200으로 연다.
 *
 * LOCKED 확인 후 한 줄에 한 명령을 전송한다.
 * MOVE 100 (기본 5 kg), MOVE 0 7.5 (mm, kg), PAUSE, RESUME,
 * STOP (취소 후 체결), STATUS (센서 및 고장 확인), RESET (고장 해제만 수행).
 *
 * 아래 GPIO, 이동 범위, 센서 보정값과 가감속은 실험용 예시다.
 * 3.3 V 로직, 공통 GND. DRV8825의 nRESET과 nSLEEP은 HIGH,
 * MODE0/1/2는 LOW/LOW/HIGH. nEN은 외부 풀업, 브레이크 해제는 외부 풀다운.
 * 모터와 브레이크 코일은 각각 전용 구동기에 연결한다.
 * 정지 및 양 끝 리미트의 NC 접점을 직렬로 GND에 연결한다.
 * 리미트 접점은 정상 이동 구간 밖에 둔다.
 * 이 입력은 감시용이다. 실제 비상 정지는 독립된 하드웨어로 구성한다.
 */
#include "rail_motion.hpp"
#include "rail_stop.hpp"
#include <Arduino.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t PIN_STEP = 18;
constexpr uint8_t PIN_DIR = 19;       // HIGH = 위치 증가
constexpr uint8_t PIN_ENABLE_N = 23;
constexpr uint8_t PIN_RELEASE = 25;   // HIGH = 브레이크 해제 요청
constexpr uint8_t PIN_LOCKED = 26;    // 체결 시 GND
constexpr uint8_t PIN_RELEASED = 27;  // 해제 시 GND
constexpr uint8_t PIN_STOP = 32;      // 정상 LOW, 정지 또는 단선 HIGH
constexpr uint8_t PIN_POSITION = 34;  // ADC1, 절대 위치 센서 + 외부 풀다운

namespace RailMotion {

const char *const STATE_NAMES[] = {"LOCKED", "UNLOCKING", "MOVING", "DECELERATING",
                                   "VERIFYING", "PAUSED", "LOCKING", "FAULT"};

static float calculated_speed_limit(float mass_kg) {
  return fminf(80.0f, fmaxf(20.0f, 100.0f - 10.0f * mass_kg));
}

static float readPosition(RailModule &rail) {
  int sum = 0;
  for (int i = 0; i < 4; ++i) {
    int raw = analogRead(PIN_POSITION);
    if (raw == 0 || raw == 4095) {
      rail.position_adc = raw;
      return NAN;
    }
    sum += raw;
  }
  rail.position_adc = sum / 4.0f;
  float mm = (rail.position_adc - ADC_ZERO) * TRAVEL_MM / (ADC_END - ADC_ZERO);
  // 끝점의 작은 측정 오차만 허용한다. 단선 등을 끝점으로 간주하지 않는다.
  return (mm < -TOLERANCE_MM || mm > TRAVEL_MM + TOLERANCE_MM) ? NAN : mm;
}

void enterState(RailModule &rail, RailState state) {
  rail.state = state;
  rail.state_since_ms = millis();
  bool stepping = state == Rail_Moving || state == Rail_Decelerating;
  if (!stepping) rail.velocity_mm_per_s = 0;
  if (state == Rail_Unlocking) {
    rail.stop_on_unlock = false;
    digitalWrite(PIN_ENABLE_N, LOW);
  }
  bool release = stepping || state == Rail_Unlocking || state == Rail_Verifying || state == Rail_Paused;
  digitalWrite(PIN_RELEASE, release ? HIGH : LOW);
  // 정상 정지 시 체결 확인까지 모터의 유지 토크를 사용한다.
  if (state == Rail_Locked || state == Rail_Fault) digitalWrite(PIN_ENABLE_N, HIGH);
  Serial.println(STATE_NAMES[state]);
}

void fail(RailModule &rail, const char *reason) {
  rail.fault = reason;
  rail.target_mm = NAN;
  enterState(rail, Rail_Fault);
  Serial.println(reason);
}

static void planStep(RailModule &rail) {
  // 출발점과 도착점 중 가까운 쪽까지의 거리로 가속/감속 속도를 제한한다.
  long ramp_steps = min(rail.steps + 1, rail.total_steps - rail.steps);
  float speed = fminf(rail.speed_limit, sqrtf(2.0f * ACCEL_MM_S2 * ramp_steps / STEPS_PER_MM));
  rail.velocity_mm_per_s = rail.direction * speed;
  rail.interval_us = (uint32_t)ceilf(1000000.0f / (speed * STEPS_PER_MM));
}

void startMoving(RailModule &rail) {
  float distance = rail.target_mm - rail.position_mm;
  if (fabsf(distance) < TOLERANCE_MM) {
    enterState(rail, Rail_Locking);
    return;
  }
  rail.start_mm = rail.position_mm;
  rail.direction = distance > 0 ? 1 : -1;
  digitalWrite(PIN_DIR, rail.direction > 0 ? HIGH : LOW);
  rail.steps = 0;
  rail.total_steps = lroundf(fabsf(distance) * STEPS_PER_MM);
  planStep(rail);
  rail.last_step_us = micros();
  enterState(rail, Rail_Moving);
}

static void finishSteps(RailModule &rail) {
  if (rail.state == Rail_Decelerating) RailStop::beginVerification(rail);
  else enterState(rail, Rail_Locking);
}

static void runMotor(RailModule &rail) {
  float expected = rail.start_mm + rail.direction * rail.steps / STEPS_PER_MM;
  if (fabsf(expected - rail.position_mm) > MAX_TRACKING_ERROR_MM) {
    fail(rail, "position tracking error");
    return;
  }
  float limit = rail.direction > 0 ? TRAVEL_MM : 0.0f;
  if (isfinite(rail.target_mm)) limit = rail.target_mm;
  if (rail.direction * (limit - rail.position_mm) <= 0) return finishSteps(rail);
  // 루프가 지연되어도 밀린 펄스를 한꺼번에 보내지 않는다.
  if ((uint32_t)(micros() - rail.last_step_us) < rail.interval_us) return;
  digitalWrite(PIN_STEP, HIGH);
  delayMicroseconds(3);
  digitalWrite(PIN_STEP, LOW);
  rail.last_step_us = micros();
  if (++rail.steps == rail.total_steps) finishSteps(rail);
  else planStep(rail);
}

void checkInputs(RailModule &rail, bool force_sample) {
  uint32_t now = millis();
  if (force_sample || now - rail.position_sample_ms >= 5) {
    rail.position_sample_ms = now;
    rail.position_mm = readPosition(rail);
  }
  bool locked = digitalRead(PIN_LOCKED) == LOW;
  bool released = digitalRead(PIN_RELEASED) == LOW;
  if (locked != rail.brake_locked || released != rail.brake_released) {
    rail.brake_since_ms = now;
    rail.brake_locked = locked;
    rail.brake_released = released;
  }
  if (rail.state == Rail_Fault) return;
  if (digitalRead(PIN_STOP) == HIGH) return fail(rail, "stop or limit open");
  if (!isfinite(rail.position_mm)) return fail(rail, "invalid position");
  if (locked && released) return fail(rail, "conflicting brake contacts");
  if (!released && (rail.state == Rail_Moving || rail.state == Rail_Decelerating ||
                    rail.state == Rail_Verifying || rail.state == Rail_Paused)) {
    fail(rail, "brake release lost");
  }
}

void update(RailModule &rail) {
  checkInputs(rail);
  uint32_t now = millis();
  uint32_t elapsed = now - rail.state_since_ms;
  bool stable = now - rail.brake_since_ms >= BRAKE_STABLE_MS;
  switch (rail.state) {
    case Rail_Locked:
      if (!rail.brake_locked) fail(rail, "lock lost");
      break;
    case Rail_Unlocking:
      if (elapsed >= BRAKE_TIMEOUT_MS) fail(rail, "unlock timeout");
      else if (fabsf(rail.position_mm - rail.start_mm) > MAX_TRACKING_ERROR_MM) {
        fail(rail, "drift during unlock");
      } else if (rail.brake_released && stable) {
        if (rail.stop_on_unlock) RailStop::beginVerification(rail);
        else startMoving(rail);
      }
      break;
    case Rail_Moving:
    case Rail_Decelerating:
      if (elapsed >= MOVE_TIMEOUT_MS) fail(rail, "move timeout");
      else runMotor(rail);
      break;
    case Rail_Verifying:
    case Rail_Paused:
      RailStop::update(rail);
      break;
    case Rail_Locking:
      if (elapsed >= BRAKE_TIMEOUT_MS) return fail(rail, "lock timeout");
      if (rail.brake_locked && stable && elapsed >= BRAKE_STABLE_MS) {
        bool finishing = isfinite(rail.target_mm);
        if (finishing && fabsf(rail.position_mm - rail.target_mm) >= TOLERANCE_MM) {
          return fail(rail, "target not reached");
        }
        enterState(rail, Rail_Locked);
        if (finishing) Serial.println("DONE");
      }
      break;
    case Rail_Fault:
      break;  // RESET 이후에도 이전 요청을 재개하지 않는다.
  }
}

static bool parseNumber(const char *s, float &value) {
  char *end;
  value = strtof(s, &end);
  return end != s && *end == '\0' && isfinite(value);
}

static void command(RailModule &rail, char *line) {
  const char *cmd = strtok(line, " \t");
  if (!cmd) return;
  const char *arg = strtok(nullptr, " \t");
  if (!strcmp(cmd, "STOP")) {
    RailStop::stop(rail);
  } else if (!strcmp(cmd, "PAUSE") && !arg) {
    RailStop::pause(rail);
  } else if (!strcmp(cmd, "RESUME") && !arg) {
    RailStop::resume(rail);
  } else if (!strcmp(cmd, "STATUS") && !arg) {
    Serial.printf("%s pos=%.2fmm adc=%.0f target=%.2fmm cmd=%.2fmm/s locked=%d released=%d stop=%d fault=%s\n",
                  STATE_NAMES[rail.state], rail.position_mm, rail.position_adc,
                  rail.target_mm, rail.velocity_mm_per_s, rail.brake_locked, rail.brake_released,
                  digitalRead(PIN_STOP), rail.fault ? rail.fault : "-");
  } else if (!strcmp(cmd, "RESET") && !arg) {
    if (rail.state != Rail_Fault || digitalRead(PIN_STOP) != LOW ||
        !isfinite(rail.position_mm) || !rail.brake_locked || rail.brake_released) {
      Serial.println("ERR check stop, position and lock");
      return;
    }
    rail.fault = nullptr;
    rail.target_mm = NAN;
    enterState(rail, Rail_Locking);
  } else if (!strcmp(cmd, "MOVE") && arg) {
    float target, mass = DEFAULT_MASS_KG;
    const char *kg = strtok(nullptr, " \t");
    if (!parseNumber(arg, target) || target < 0 || target > TRAVEL_MM ||
        (kg && (!parseNumber(kg, mass) || mass <= 0)) || strtok(nullptr, " \t")) {
      Serial.println("ERR MOVE <mm> [kg]");
      return;
    }
    if (rail.state != Rail_Locked) {
      Serial.println("ERR not locked or busy");
      return;
    }
    rail.start_mm = rail.position_mm;
    rail.target_mm = target;
    rail.speed_limit = fminf(MAX_SPEED_MM_S, calculated_speed_limit(mass));
    if (fabsf(target - rail.position_mm) < TOLERANCE_MM) Serial.println("DONE");
    else enterState(rail, Rail_Unlocking);
  } else {
    Serial.println("ERR MOVE <mm> [kg] | PAUSE | RESUME | STOP | STATUS | RESET");
  }
}

// 줄바꿈을 기다리면서도 계속 정지 입력을 확인한다. 긴 줄은 통째로 버린다.
void readCommand(RailModule &rail) {
  static char line[48];
  static size_t length = 0;
  static bool invalid = false;
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == '\n' || c == '\r') {
    line[length] = '\0';
    if (invalid) Serial.println("ERR invalid line");
    else if (length) command(rail, line);
    length = 0;
    invalid = false;
  } else if (length < sizeof(line) - 1 && c != '\0') {
    line[length++] = c;
  } else {
    invalid = true;
  }
}

void init(RailModule &rail) {
  pinMode(PIN_ENABLE_N, OUTPUT);
  digitalWrite(PIN_ENABLE_N, HIGH);
  pinMode(PIN_RELEASE, OUTPUT);
  digitalWrite(PIN_RELEASE, LOW);
  pinMode(PIN_STEP, OUTPUT);
  digitalWrite(PIN_STEP, LOW);
  pinMode(PIN_DIR, OUTPUT);
  pinMode(PIN_LOCKED, INPUT_PULLUP);
  pinMode(PIN_RELEASED, INPUT_PULLUP);
  pinMode(PIN_STOP, INPUT_PULLUP);
  analogReadResolution(12);
  rail.position_mm = readPosition(rail);
  enterState(rail, Rail_Locking);
}

}  // namespace RailMotion

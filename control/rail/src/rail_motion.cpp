/*
 * ESP32 Dev Module 수평 레일 실험. Arduino IDE에서는 이 파일만
 * rail_motion/rail_motion.ino로 열어 사용한다.
 * PlatformIO에서는 control/rail에서 pio run으로 빌드한다.
 * 시리얼 모니터는 pio device monitor --baud 115200으로 연다.
 *
 * 115200 baud에서 LOCKED 확인 후 한 줄에 한 명령을 전송한다.
 * MOVE 100 (기본 5 kg), MOVE 0 7.5 (mm, kg), STOP (취소 후 체결),
 * STATUS (센서 및 고장 확인), RESET (고장 해제만 수행).
 *
 * 아래 GPIO, 이동 범위, 센서 보정값과 가감속은 실험용 예시다.
 * 3.3 V 로직, 공통 GND. DRV8825의 nRESET과 nSLEEP은 HIGH,
 * MODE0/1/2는 LOW/LOW/HIGH. nEN은 외부 풀업, 브레이크 해제는 외부 풀다운.
 * 모터와 브레이크 코일은 각각 전용 구동기에 연결한다.
 * 정지 및 양 끝 리미트의 NC 접점을 직렬로 GND에 연결한다.
 * 리미트 접점은 정상 이동 구간 밖에 둔다.
 * 이 입력은 감시용이다. 실제 비상 정지는 독립된 하드웨어로 구성한다.
 */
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

enum RailState { Rail_Locked, Rail_Unlocking, Rail_Moving, Rail_Locking, Rail_Fault };
const char *const STATE_NAMES[] = {"LOCKED", "UNLOCKING", "MOVING", "LOCKING", "FAULT"};

struct RailModule {
  RailState state = Rail_Locking;  // 부팅 시 실제 체결 확인부터 시작
  uint32_t state_since_ms = 0;
  bool brake_locked = false;
  bool brake_released = false;
  uint32_t brake_since_ms = 0;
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
  const char *fault = nullptr;
} rail;

static float calculated_speed_limit(float mass_kg) {
  return fminf(80.0f, fmaxf(20.0f, 100.0f - 10.0f * mass_kg));
}

static float readPosition() {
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

static void enterState(RailState state) {
  rail.state = state;
  rail.state_since_ms = millis();
  if (state != Rail_Moving) rail.velocity_mm_per_s = 0;
  if (state == Rail_Unlocking) digitalWrite(PIN_ENABLE_N, LOW);
  digitalWrite(PIN_RELEASE, state == Rail_Unlocking || state == Rail_Moving ? HIGH : LOW);
  // 정상 정지 시 체결 확인까지 모터의 유지 토크를 사용한다.
  if (state == Rail_Locked || state == Rail_Fault) digitalWrite(PIN_ENABLE_N, HIGH);
  Serial.println(STATE_NAMES[state]);
}

static void fail(const char *reason) {
  rail.fault = reason;
  enterState(Rail_Fault);
  Serial.println(reason);
}

static void planStep() {
  // 출발점과 도착점 중 가까운 쪽까지의 거리로 가속/감속 속도를 제한한다.
  long ramp_steps = min(rail.steps + 1, rail.total_steps - rail.steps);
  float speed = fminf(rail.speed_limit, sqrtf(2.0f * ACCEL_MM_S2 * ramp_steps / STEPS_PER_MM));
  rail.velocity_mm_per_s = rail.direction * speed;
  rail.interval_us = (uint32_t)ceilf(1000000.0f / (speed * STEPS_PER_MM));
}

static void startMoving() {
  float distance = rail.target_mm - rail.position_mm;
  if (fabsf(distance) < TOLERANCE_MM) {
    enterState(Rail_Locking);
    return;
  }
  rail.start_mm = rail.position_mm;
  rail.direction = distance > 0 ? 1 : -1;
  digitalWrite(PIN_DIR, rail.direction > 0 ? HIGH : LOW);
  rail.steps = 0;
  rail.total_steps = lroundf(fabsf(distance) * STEPS_PER_MM);
  planStep();
  rail.last_step_us = micros();
  enterState(Rail_Moving);
}

static void runMotor() {
  float expected = rail.start_mm + rail.direction * rail.steps / STEPS_PER_MM;
  if (fabsf(expected - rail.position_mm) > MAX_TRACKING_ERROR_MM) {
    fail("position tracking error");
    return;
  }
  if (rail.direction * (rail.target_mm - rail.position_mm) <= 0) {
    enterState(Rail_Locking);
    return;
  }
  // 루프가 지연되어도 밀린 펄스를 한꺼번에 보내지 않는다.
  if ((uint32_t)(micros() - rail.last_step_us) < rail.interval_us) return;
  digitalWrite(PIN_STEP, HIGH);
  delayMicroseconds(3);
  digitalWrite(PIN_STEP, LOW);
  rail.last_step_us = micros();
  if (++rail.steps == rail.total_steps) enterState(Rail_Locking);
  else planStep();
}

static void rail_update() {
  uint32_t now = millis();
  static uint32_t last_sample_ms = 0;
  if (now - last_sample_ms >= 5) {
    last_sample_ms = now;
    rail.position_mm = readPosition();
  }
  bool locked = digitalRead(PIN_LOCKED) == LOW;
  bool released = digitalRead(PIN_RELEASED) == LOW;
  if (locked != rail.brake_locked || released != rail.brake_released) {
    rail.brake_since_ms = now;
    rail.brake_locked = locked;
    rail.brake_released = released;
  }
  if (rail.state == Rail_Fault) return;
  if (digitalRead(PIN_STOP) == HIGH) return fail("stop or limit open");
  if (!isfinite(rail.position_mm)) return fail("invalid position");
  if (locked && released) return fail("conflicting brake contacts");

  uint32_t elapsed = now - rail.state_since_ms;
  bool stable = now - rail.brake_since_ms >= BRAKE_STABLE_MS;
  switch (rail.state) {
    case Rail_Locked:
      if (!locked) fail("lock lost");
      break;
    case Rail_Unlocking:
      if (elapsed >= BRAKE_TIMEOUT_MS) fail("unlock timeout");
      else if (fabsf(rail.position_mm - rail.start_mm) > MAX_TRACKING_ERROR_MM) {
        fail("drift during unlock");
      } else if (released && stable) startMoving();
      break;
    case Rail_Moving:
      if (!released) fail("brake release lost");
      else if (elapsed >= MOVE_TIMEOUT_MS) fail("move timeout");
      else runMotor();
      break;
    case Rail_Locking:
      if (elapsed >= BRAKE_TIMEOUT_MS) return fail("lock timeout");
      if (locked && stable && elapsed >= BRAKE_STABLE_MS) {
        bool finishing = isfinite(rail.target_mm);
        if (finishing && fabsf(rail.position_mm - rail.target_mm) >= TOLERANCE_MM) {
          return fail("target not reached");
        }
        enterState(Rail_Locked);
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

static void command(char *line) {
  const char *cmd = strtok(line, " \t");
  if (!cmd) return;
  const char *arg = strtok(nullptr, " \t");
  if (!strcmp(cmd, "STOP")) {
    rail.target_mm = NAN;
    if (rail.state == Rail_Unlocking || rail.state == Rail_Moving) enterState(Rail_Locking);
    Serial.println("STOP requested");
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
    enterState(Rail_Locking);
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
    else enterState(Rail_Unlocking);
  } else {
    Serial.println("ERR MOVE <mm> [kg] | STOP | STATUS | RESET");
  }
}

// 줄바꿈을 기다리면서도 계속 정지 입력을 확인한다. 긴 줄은 통째로 버린다.
static void readCommand() {
  static char line[48];
  static size_t length = 0;
  static bool invalid = false;
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == '\n' || c == '\r') {
    line[length] = '\0';
    if (invalid) Serial.println("ERR invalid line");
    else if (length) command(line);
    length = 0;
    invalid = false;
  } else if (length < sizeof(line) - 1 && c != '\0') {
    line[length++] = c;
  } else {
    invalid = true;
  }
}

void setup() {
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
  Serial.begin(115200);
  rail.position_mm = readPosition();
  enterState(Rail_Locking);
}

void loop() {
  rail_update();
  readCommand();
}

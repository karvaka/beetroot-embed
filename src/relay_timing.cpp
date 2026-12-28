#include <Arduino.h>

namespace {
constexpr uint8_t DRIVE_PIN = 21;    // HIGH відкриває BC547B і вмикає модуль.
constexpr uint8_t CONTACT_PIN = 16;  // NO → GPIO16, COM → GND, без навантаження.
constexpr unsigned CYCLES = 10;
constexpr uint32_t DWELL_MS = 1000;
constexpr uint32_t QUIET_US = 10000;
constexpr uint32_t TIMEOUT_US = 250000;

struct Timing {
  uint32_t firstUs;
  uint32_t stableUs;
};

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
volatile int targetLevel = LOW;
volatile bool sawTarget = false;
volatile uint32_t firstEdgeUs = 0;
volatile uint32_t lastEdgeUs = 0;

void ARDUINO_ISR_ATTR onContactChange() {
  portENTER_CRITICAL_ISR(&mux);
  lastEdgeUs = micros();
  if (!sawTarget && digitalRead(CONTACT_PIN) == targetLevel) {
    firstEdgeUs = lastEdgeUs;
    sawTarget = true;
  }
  portEXIT_CRITICAL_ISR(&mux);
}

bool measure(bool turnOn, Timing &result) {
  // Обмежуємо перевірку початкового стану поточною паузою навіть після
  // тривалого очікування команди й переповнення micros().
  portENTER_CRITICAL(&mux);
  lastEdgeUs = micros();
  portEXIT_CRITICAL(&mux);
  delay(DWELL_MS);  // Пауза між командами поза заміром.
  const int target = turnOn ? LOW : HIGH;

  portENTER_CRITICAL(&mux);
  // До команди контакт має бути стабільним у протилежному стані.
  if (digitalRead(CONTACT_PIN) == target || micros() - lastEdgeUs < QUIET_US) {
    portEXIT_CRITICAL(&mux);
    return false;
  }
  targetLevel = target;
  sawTarget = false;
  const uint32_t startUs = micros();
  digitalWrite(DRIVE_PIN, turnOn ? HIGH : LOW);
  portEXIT_CRITICAL(&mux);

  for (;;) {
    delay(1);  // Час фронтів фіксує ISR, поки основний цикл чекає.
    portENTER_CRITICAL(&mux);
    const uint32_t nowUs = micros();
    const bool stable = sawTarget && nowUs - lastEdgeUs >= QUIET_US &&
                        digitalRead(CONTACT_PIN) == target;
    if (stable) {
      // Останній фронт позначає початок стабільного стану. 10 мс не додаємо.
      result = {firstEdgeUs - startUs, lastEdgeUs - startUs};
    }
    portEXIT_CRITICAL(&mux);
    if (stable) return result.stableUs <= TIMEOUT_US;
    if (nowUs - startUs >= TIMEOUT_US + QUIET_US) return false;
  }
}

void runSeries() {
  Timing sumOn{}, sumOff{};
  Serial.println("cycle,on_first_us,off_first_us,on_stable_us,off_stable_us");
  for (unsigned cycle = 1; cycle <= CYCLES; ++cycle) {
    Timing on{}, off{};
    const bool closed = measure(true, on);
    if (!closed || !measure(false, off)) {
      digitalWrite(DRIVE_PIN, LOW);
      Serial.printf("ERROR,%u,%s,перевірте стан COM–NO та живлення реле\n",
                    cycle, closed ? "OFF" : "ON");
      return;
    }
    sumOn.firstUs += on.firstUs;
    sumOff.firstUs += off.firstUs;
    sumOn.stableUs += on.stableUs;
    sumOff.stableUs += off.stableUs;
    Serial.printf("%u,%lu,%lu,%lu,%lu\n", cycle,
                  static_cast<unsigned long>(on.firstUs), static_cast<unsigned long>(off.firstUs),
                  static_cast<unsigned long>(on.stableUs), static_cast<unsigned long>(off.stableUs));
  }
  constexpr double count = CYCLES;
  Serial.printf("AVG,%.1f,%.1f,%.1f,%.1f\n", sumOn.firstUs / count, sumOff.firstUs / count,
                sumOn.stableUs / count, sumOff.stableUs / count);
}
}  // namespace

void setup() {
  pinMode(DRIVE_PIN, OUTPUT);
  digitalWrite(DRIVE_PIN, LOW);
  pinMode(CONTACT_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(CONTACT_PIN), onContactChange, CHANGE);
  Serial.begin(115200);
  Serial.println("Надішліть r для запуску серії вимірювань реле.");
}

void loop() {
  if (Serial.available() && Serial.read() == 'r') {
    runSeries();
    // Ігноруємо повторні натискання, що надійшли під час вимірювань.
    while (Serial.available()) Serial.read();
    Serial.println("Готово. Для нової серії надішліть r.");
  }
  delay(1);
}

#include <Arduino.h>

namespace {
struct Led {
  const uint32_t pin;
  const uint32_t intervalMs;
  PinStatus level;
  uint32_t lastToggleMs;
};

// На старті всі вимкнені. Вбудований світлодіод PC13 світиться при LOW.
Led leds[] = {
    {PB0,  200, LOW,  0},
    {PB1,  500, LOW,  0},
    {PC13, 1000, HIGH, 0},
};

bool updateLed(Led &led, uint32_t nowMs) {
  const uint32_t elapsed = nowMs - led.lastToggleMs;
  if (elapsed < led.intervalMs) return false;

  // Зберігаємо ритм навіть після пропущених інтервалів.
  const uint32_t steps = elapsed / led.intervalMs;
  led.lastToggleMs += steps * led.intervalMs;
  if (steps % 2 == 0) return false;

  led.level = led.level == LOW ? HIGH : LOW;
  digitalWrite(led.pin, led.level);
  return true;
}

void reportLevels(uint32_t nowMs) {
  // Пропускаємо запис, якщо монітор закритий або буфер USB зайнятий.
  if (!Serial.dtr() || Serial.availableForWrite() < 40) return;
  Serial.print(nowMs);
  Serial.print(" ms  PB0=");
  Serial.print(digitalRead(PB0));
  Serial.print(" PB1=");
  Serial.print(digitalRead(PB1));
  Serial.print(" PC13=");
  Serial.println(digitalRead(PC13));
}
}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t startMs = millis();
  for (auto &led : leds) {
    pinMode(led.pin, OUTPUT);
    digitalWrite(led.pin, led.level);
    led.lastToggleMs = startMs;
  }
}

void loop() {
  const uint32_t nowMs = millis();
  bool changed = false;
  for (auto &led : leds) {
    if (updateLed(led, nowMs)) changed = true;
  }
  if (changed) reportLevels(nowMs);
}

#include <Arduino.h>
#include <cmath>

namespace {
constexpr uint32_t LED_PIN = PC13;  // Active-low user LED on the WeAct Black Pill.
constexpr uint32_t PWM_US = 1000;   // 1 kHz software PWM
constexpr uint32_t FADE_MS = 10000;  // 5 s to full brightness, 5 s back to dark
constexpr uint32_t FRAMES = FADE_MS * 1000 / PWM_US;
constexpr uint32_t REPORT_FRAMES = 50;

uint32_t pulseWidth(uint32_t frame) {
  // Ease both ends of the fade and compensate for perceived LED brightness.
  const float angle = TWO_PI * frame / FRAMES;
  const float brightness = 0.5f - 0.5f * std::cos(angle);
  return static_cast<uint32_t>(brightness * brightness * PWM_US + 0.5f);
}
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  Serial.begin(115200);
}

void loop() {
  static uint32_t startUs = micros();
  static uint32_t frame = 0;
  static uint32_t onUs = 0;
  static bool on = false;

  const uint32_t elapsed = micros() - startUs;
  const uint32_t steps = elapsed / PWM_US;
  if (steps) {
    startUs += steps * PWM_US;
    frame = (frame + steps) % FRAMES;
    onUs = pulseWidth(frame);
  }

  const bool active = (elapsed % PWM_US) < onUs;
  if (active != on) {
    digitalWrite(LED_PIN, active ? LOW : HIGH);
    on = active;
  }

  if (steps && frame % REPORT_FRAMES == 0 && Serial && Serial.availableForWrite() >= 48) {
    Serial.print(millis());
    Serial.print(" ms  PC13 on_us=");
    Serial.print(onUs);
    Serial.println(digitalRead(LED_PIN) == LOW ? " LOW" : " HIGH");
  }
}

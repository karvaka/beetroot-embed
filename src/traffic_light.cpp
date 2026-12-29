#include <Arduino.h>
#include "Debounce.h"
#include "TrafficLight.h"

namespace {
constexpr uint8_t RED_PIN = 4;
constexpr uint8_t YELLOW_PIN = 5;
constexpr uint8_t GREEN_PIN = 7;
constexpr uint8_t MODE_BUTTON_PIN = 0;
constexpr uint32_t BAUD = 115200;

traffic::TrafficLight light;

const char *stateName(traffic::State state) {
  using traffic::State;
  switch (state) {
    case State::Green:          return "Green";
    case State::FlashingGreen:  return "FlashingGreen";
    case State::Yellow:         return "Yellow";
    case State::Red:            return "Red";
    case State::RedYellow:      return "RedYellow";
    case State::FlashingYellow: return "FlashingYellow";
  }
  return "?";
}

void readControls(uint32_t nowMs) {
  // Кнопку BOOT опитуємо з фільтром брязкоту з попередньої вправи.
  static debounce::PollFilter button;
  static uint32_t lastPollUs = 0;
  const uint32_t nowUs = micros();
  if (nowUs - lastPollUs >= debounce::POLL_US) {
    lastPollUs = nowUs;
    if (button.update(nowUs, digitalRead(MODE_BUTTON_PIN) == LOW)) {
      light.setFlashingYellow(!light.isFlashingYellow(), nowMs);
    }
  }

  // Команди дозволяють відтворити обидва режими без натискання кнопки.
  if (Serial.available()) {
    const int cmd = Serial.read();
    if (cmd == 'f') light.setFlashingYellow(true, nowMs);
    if (cmd == 'n') light.setFlashingYellow(false, nowMs);
  }
}

void show(const traffic::Lights &next, uint32_t nowMs) {
  static traffic::Lights previous{};
  if (previous.state == next.state && previous.red == next.red &&
      previous.yellow == next.yellow && previous.green == next.green) return;

  // Спершу гасимо зайві сигнали, щоб червоний і зелений не збіглися.
  if (!next.red) digitalWrite(RED_PIN, LOW);
  if (!next.yellow) digitalWrite(YELLOW_PIN, LOW);
  if (!next.green) digitalWrite(GREEN_PIN, LOW);
  if (next.red) digitalWrite(RED_PIN, HIGH);
  if (next.yellow) digitalWrite(YELLOW_PIN, HIGH);
  if (next.green) digitalWrite(GREEN_PIN, HIGH);
  previous = next;

  // Зчитуємо рівні пінів після зміни сигналів.
  Serial.printf("%lu,%s,%d,%d,%d\n", static_cast<unsigned long>(nowMs),
                stateName(next.state), digitalRead(RED_PIN),
                digitalRead(YELLOW_PIN), digitalRead(GREEN_PIN));
}
}

void setup() {
  for (uint8_t pin : {RED_PIN, YELLOW_PIN, GREEN_PIN}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  pinMode(MODE_BUTTON_PIN, INPUT_PULLUP);
  Serial.begin(BAUD);
  Serial.println("ms,state,red,yellow,green");
  light.begin(millis());
}

void loop() {
  const uint32_t nowMs = millis();
  readControls(nowMs);
  show(light.update(nowMs), nowMs);
}

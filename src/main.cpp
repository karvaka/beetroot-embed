#include <Arduino.h>

constexpr uint8_t RED_LED_PIN = 4;
constexpr uint8_t BLUE_LED_PIN = 5;
constexpr uint8_t EXTERNAL_BUTTON_PIN = 21;
constexpr uint8_t BOOT_BUTTON_PIN = 0;
constexpr uint32_t DEBOUNCE_MS = 30;

enum class Mode { FastSync, SlowAlternate };
volatile Mode mode = Mode::FastSync;

// Кожна кнопка має свій час останнього натискання.
void ARDUINO_ISR_ATTR recordPress(Mode selected, uint32_t &lastPressMs) {
  const uint32_t now = millis();
  if (now - lastPressMs < DEBOUNCE_MS) {
    return;  // Ігноруємо брязкіт контактів.
  }
  lastPressMs = now;
  mode = selected;
}

void ARDUINO_ISR_ATTR selectFastSync() {
  static uint32_t lastPressMs = UINT32_MAX - DEBOUNCE_MS;
  recordPress(Mode::FastSync, lastPressMs);
}

void ARDUINO_ISR_ATTR selectSlowAlternate() {
  static uint32_t lastPressMs = UINT32_MAX - DEBOUNCE_MS;
  recordPress(Mode::SlowAlternate, lastPressMs);
}

void setup() {
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BLUE_LED_PIN, OUTPUT);

  pinMode(EXTERNAL_BUTTON_PIN, INPUT_PULLUP);
  pinMode(BOOT_BUTTON_PIN, INPUT);

  // Натискання замикає вхід на GND, тому сигнал переходить з HIGH у LOW.
  attachInterrupt(EXTERNAL_BUTTON_PIN, selectFastSync, FALLING);
  attachInterrupt(BOOT_BUTTON_PIN, selectSlowAlternate, FALLING);
}

void loop() {
  static bool redOn = true;
  digitalWrite(RED_LED_PIN, redOn);

  if (mode == Mode::FastSync) {
    digitalWrite(BLUE_LED_PIN, redOn);
    delay(200);
  } else {
    digitalWrite(BLUE_LED_PIN, !redOn);
    delay(1000);
  }

  redOn = !redOn;
}

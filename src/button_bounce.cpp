#include <Arduino.h>

constexpr uint8_t BUTTON_IN = 16;
constexpr uint32_t WINDOW_MS = 50;

// Лічильник не скидаємо. Переривання працює і під час delay().
volatile uint32_t buttonCounter = 0;

void IRAM_ATTR buttonISR() {
  buttonCounter = buttonCounter + 1;
}

void setup() {
  pinMode(BUTTON_IN, INPUT_PULLUP);
  Serial.begin(115200);
  attachInterrupt(digitalPinToInterrupt(BUTTON_IN), buttonISR, FALLING);
  Serial.println("press,esp_falling,total_falling,status");
}

void loop() {
  static uint32_t baseline = 0;
  static unsigned long press = 0;
  if (buttonCounter == baseline) {
    delay(1);
    return;
  }

  // Тримай кнопку натиснутою понад 100 мс. Рахуємо всі спади,
  // включно з першим. Це вікно вимірювання, без фільтрації імпульсів.
  delay(WINDOW_MS);
  const uint32_t sample = buttonCounter;
  const bool held = digitalRead(BUTTON_IN) == LOW;
  Serial.printf("%lu,%lu,%lu,%s\n", ++press,
                static_cast<unsigned long>(sample - baseline),
                static_cast<unsigned long>(sample), held ? "OK" : "CHECK");

  // Брязкіт під час відпускання лишається у загальному лічильнику,
  // але не зараховується до наступного натискання.
  uint32_t highSince = millis();
  while (millis() - highSince < WINDOW_MS) {
    if (digitalRead(BUTTON_IN) == LOW) {
      highSince = millis();
    }
    delay(1);
  }
  baseline = buttonCounter;
}

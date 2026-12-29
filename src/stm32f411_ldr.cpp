#include <Arduino.h>

namespace {
constexpr uint32_t SENSOR_PIN = PA4;  // 3V3 → фоторезистор → PA4 → 10 кОм → GND
constexpr uint32_t LED_PIN = PA1;     // PA1 → 220 Ом → анод світлодіода, катод → GND
constexpr uint32_t BAUD = 115200;
constexpr uint32_t SAMPLE_MS = 10;
constexpr uint32_t REPORT_MS = 100;
constexpr uint32_t PWM_HZ = 1000;
constexpr int BITS = 12;
constexpr uint32_t MAX_LEVEL = (1UL << BITS) - 1;
constexpr float FILTER_GAIN = 0.125f;

// USART2 передає дані з PA2 на RXD адаптера. PA3 залишається вільним.
Uart adapter(PA3, PA2);

uint32_t ledDuty(uint32_t light) {
  // Інвертуємо сигнал і враховуємо нелінійне сприйняття яскравості.
  const uint32_t darkness = MAX_LEVEL - light;
  return (darkness * darkness + MAX_LEVEL / 2) / MAX_LEVEL;
}
}

void setup() {
  analogReadResolution(BITS);
  analogWriteResolution(BITS);
  analogWriteFrequency(PWM_HZ);
  adapter.begin(BAUD);
  Serial.begin(BAUD);
}

void loop() {
  static uint32_t lastSampleMs = 0;
  static uint32_t lastReportMs = 0;
  const uint32_t now = millis();
  if (now - lastSampleMs < SAMPLE_MS) return;
  lastSampleMs = now;

  const uint32_t raw = analogRead(SENSOR_PIN);
  // Перший відлік одразу задає яскравість. Наступні зміни згладжуємо.
  static float filtered = raw;
  filtered += FILTER_GAIN * (raw - filtered);
  const uint32_t light = static_cast<uint32_t>(filtered + 0.5f);
  const uint32_t duty = ledDuty(light);
  analogWrite(LED_PIN, duty);

  if (now - lastReportMs < REPORT_MS) return;
  lastReportMs = now;
  char row[80];
  const uint32_t percent = (100 * duty + MAX_LEVEL / 2) / MAX_LEVEL;
  const int length = snprintf(row, sizeof(row),
                              "%lu ms  ADC=%lu  avg=%lu  PWM=%lu/%lu (%lu%%)\r\n",
                              now, raw, light, duty, MAX_LEVEL, percent);
  adapter.print(row);
  if (Serial.dtr() && Serial.availableForWrite() >= length) Serial.print(row);
}

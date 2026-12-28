#include <Arduino.h>
#include <math.h>

// 3V3 ── LDR ──┬── 10 кОм ── GND
//              └── GPIO6 (ADC1_CH5)
constexpr uint8_t LDR_PIN = 6;
constexpr uint32_t SAMPLE_PERIOD_MS = 100;
constexpr float ADC_MAX = 4095.0f;
constexpr float UREF_MV = 3100.0f;

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
}

void loop() {
  static uint32_t lastSampleMs = millis();
  static uint32_t row = 0;
  const uint32_t now = millis();
  const uint32_t elapsed = now - lastSampleMs;
  if (elapsed < SAMPLE_PERIOD_MS) {
    delay(1);
    return;
  }
  // Зберігаємо період 100 мс незалежно від часу друку в консоль.
  lastSampleMs += (elapsed / SAMPLE_PERIOD_MS) * SAMPLE_PERIOD_MS;

  // Два послідовні вимірювання на тому самому вході.
  const uint16_t raw = analogRead(LDR_PIN);
  const int32_t measuredMv = analogReadMilliVolts(LDR_PIN);
  const float calculatedMv = raw * UREF_MV / ADC_MAX;

  if (row++ % 20 == 0) {
    Serial.println("  Time(ms) |  RAW | U_calc(mV) | U_meas(mV) | Error(%)");
  }
  Serial.printf("%10lu | %4u | %10.2f | %10ld | ",
                static_cast<unsigned long>(now), static_cast<unsigned>(raw),
                calculatedMv, static_cast<long>(measuredMv));

  // За основу порівняння беремо каліброване значення у мілівольтах.
  if (measuredMv > 0) {
    const float errorPct = 100.0f * fabsf(calculatedMv - measuredMv) / measuredMv;
    Serial.printf("%8.2f\n", errorPct);
  } else {
    Serial.println("     N/A");
  }
}

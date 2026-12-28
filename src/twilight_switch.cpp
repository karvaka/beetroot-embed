#include <Arduino.h>

constexpr uint8_t LDR_PIN = 6;     // Вузол між LDR і R2 (10 кОм)
constexpr uint8_t RELAY_PIN = 21;  // Через R3 (10 кОм) на базу BC547B

constexpr uint16_t THRESHOLD_DARK = 800;
constexpr uint16_t THRESHOLD_LIGHT = 1600;
constexpr uint32_t SAMPLE_PERIOD_MS = 100;
static_assert(0 < THRESHOLD_DARK && THRESHOLD_DARK < THRESHOLD_LIGHT && THRESHOLD_LIGHT < 4095,
              "Check ADC thresholds");

bool relayOn = false;

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);  // Реле вимкнене до першого вимірювання.

  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
}

void loop() {
  const uint16_t adc = analogRead(LDR_PIN);

  // BC547B інвертує сигнал. HIGH на виході дає LOW на вході IN модуля.
  if (adc < THRESHOLD_DARK && !relayOn) {
    relayOn = true;
    digitalWrite(RELAY_PIN, HIGH);
  } else if (adc > THRESHOLD_LIGHT && relayOn) {
    relayOn = false;
    digitalWrite(RELAY_PIN, LOW);
  }
  // На обох порогах і між ними попередній стан зберігається.

  Serial.printf("ADC=%4u | GPIO%u=%s | Relay=%s\n",
                static_cast<unsigned>(adc), static_cast<unsigned>(RELAY_PIN),
                relayOn ? "HIGH" : "LOW", relayOn ? "ON" : "OFF");
  delay(SAMPLE_PERIOD_MS);
}

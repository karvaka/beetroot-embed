#include <Arduino.h>
#include "LdrSwitch.h"

namespace {
constexpr uint32_t LDR_PIN = PA4;  // 3V3 → LDR → PA4 (ADC1_IN4) → 10 кОм → GND
constexpr uint32_t LED_PIN = PA1;  // PA1 → 220 Ом → анод LED, катод → GND
constexpr uint32_t BAUD = 115200;
constexpr uint32_t SAMPLE_MS = 50;
constexpr uint32_t ADC_TIMEOUT_MS = 10;

Uart adapter(PA3, PA2);  // PA2 → RXD адаптера, PA3 вільний.
ADC_HandleTypeDef adc{};
bool adcReady = false;

bool initAdc() {
  pinMode(LDR_PIN, INPUT_ANALOG);
  __HAL_RCC_ADC1_CLK_ENABLE();
  adc.Instance = ADC1;
  adc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  adc.Init.Resolution = ADC_RESOLUTION_12B;
  adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  adc.Init.ScanConvMode = DISABLE;
  adc.Init.ContinuousConvMode = DISABLE;
  adc.Init.NbrOfConversion = 1;
  adc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  adc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&adc) != HAL_OK) return false;

  ADC_ChannelConfTypeDef channel{};
  channel.Channel = ADC_CHANNEL_4;
  channel.Rank = 1;
  channel.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  return HAL_ADC_ConfigChannel(&adc, &channel) == HAL_OK;
}

// Кожний виклик запускає рівно одне перетворення ADC1.
bool readOnce(uint16_t &raw) {
  if (HAL_ADC_Start(&adc) != HAL_OK) return false;
  const bool valid = HAL_ADC_PollForConversion(&adc, ADC_TIMEOUT_MS) == HAL_OK;
  if (valid) raw = static_cast<uint16_t>(HAL_ADC_GetValue(&adc));
  return HAL_ADC_Stop(&adc) == HAL_OK && valid;
}

void report(Print &out, uint32_t ms, uint16_t raw, const ldr::LightSwitch &light) {
  out.print(ms);
  out.print(" ms  RAW=");
  out.print(raw);
  out.print("  SMA=");
  out.print(light.average(), 1);
  out.print("  LED=");
  out.print(light.ledOn() ? "ON" : "OFF");
  if (!light.ready()) out.print("  (заповнення)");
  out.println();
}
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  adapter.begin(BAUD);
  Serial.begin(BAUD);
  adcReady = initAdc();
}

void loop() {
  static ldr::LightSwitch light;
  static uint32_t lastSampleMs = 0;
  const uint32_t now = millis();
  if (now - lastSampleMs < SAMPLE_MS) return;
  lastSampleMs = now;

  uint16_t raw;
  if (!adcReady || !readOnce(raw)) {
    // Невдалий вимір не додаємо у вікно SMA.
    adapter.println("Помилка ADC1");
    if (Serial.dtr()) Serial.println("Помилка ADC1");
    return;
  }

  const bool wasOn = light.ledOn();
  light.add(raw);
  if (light.ledOn() != wasOn) {
    digitalWrite(LED_PIN, light.ledOn() ? HIGH : LOW);
  }
  report(adapter, now, raw, light);
  if (Serial.dtr() && Serial.availableForWrite() >= 64) report(Serial, now, raw, light);
}

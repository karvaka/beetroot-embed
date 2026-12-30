#include <Arduino.h>
#include <stm32f4xx_ll_adc.h>
#include "PotAdc.h"

namespace {
constexpr uint32_t BAUD = 115200;
constexpr uint32_t SAMPLE_MS = 100;
constexpr uint32_t ADC_TIMEOUT_MS = 10;
constexpr uint8_t VREF_SAMPLES = 16;
constexpr uint8_t HEADER_ROWS = 50;

Uart adapter(PA3, PA2);  // Додатковий вихід на RXD адаптера через PA2.
ADC_HandleTypeDef adc{};
bool adcReady = false;

bool selectChannel(uint32_t channel) {
  ADC_ChannelConfTypeDef config{};
  config.Channel = channel;
  config.Rank = 1;
  config.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  return HAL_ADC_ConfigChannel(&adc, &config) == HAL_OK;
}

bool initAdc() {
  pinMode(PA4, INPUT_ANALOG);  // Повзунок потенціометра на ADC1_IN4.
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
  // Вмикаємо внутрішнє джерело заздалегідь, до першого виміру.
  return HAL_ADC_Init(&adc) == HAL_OK && selectChannel(ADC_CHANNEL_VREFINT);
}

bool readOnce(uint16_t &raw) {
  if (HAL_ADC_Start(&adc) != HAL_OK) return false;
  const bool ok = HAL_ADC_PollForConversion(&adc, ADC_TIMEOUT_MS) == HAL_OK;
  if (ok) raw = static_cast<uint16_t>(HAL_ADC_GetValue(&adc));
  return HAL_ADC_Stop(&adc) == HAL_OK && ok;
}

bool sample(uint16_t &raw, float &vrefRaw) {
  // Після зміни каналу відкидаємо перше перетворення.
  uint16_t value;
  if (!selectChannel(ADC_CHANNEL_VREFINT) || !readOnce(value)) return false;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < VREF_SAMPLES; ++i) {
    if (!readOnce(value)) return false;
    sum += value;
  }
  vrefRaw = static_cast<float>(sum) / VREF_SAMPLES;
  return selectChannel(ADC_CHANNEL_4) && readOnce(value) && readOnce(raw);
}

void column(Print &out, float value, int decimals) {
  if (isfinite(value)) out.print(value, decimals);
  else out.print("N/A");
  out.print("\t\t");
}

void report(Print &out, bool header, uint32_t ms, uint16_t raw, float vrefRaw,
            const pot::Measurement &m) {
  if (header) {
    out.print("# ADC1 PA4, 12 bit, 1:1, 100 ms, VREFINT_CAL=");
    out.println(*VREFINT_CAL_ADDR);
    out.println("RAW\tU_manual(mV)\tU_cali(mV)\tError(%)\tVDDA(mV)\tVREF_raw\tms");
  }
  out.print(raw);
  out.print('\t');
  column(out, m.manualMv, 1);
  column(out, m.calibratedMv, 1);
  column(out, m.errorPct, 2);
  column(out, m.vddaMv, 1);
  out.print(vrefRaw, 4);
  out.print('\t');
  out.println(ms);
}
}

void setup() {
  adapter.begin(BAUD);
  Serial.begin(BAUD);
  adcReady = initAdc();
}

void loop() {
  static uint32_t lastMs = 0;
  static uint8_t row = 0;
  static bool usbConnected = false;
  const uint32_t now = millis();
  if (now - lastMs < SAMPLE_MS) return;
  lastMs = now;

  uint16_t raw;
  float vrefRaw;
  if (!adcReady || !sample(raw, vrefRaw)) {
    adapter.println("Помилка ADC1");
    if (Serial.dtr()) Serial.println("Помилка ADC1");
    return;
  }
  const auto m = pot::calculate(raw, vrefRaw, *VREFINT_CAL_ADDR, VREFINT_CAL_VREF);
  report(adapter, row == 0, now, raw, vrefRaw, m);
  const bool usbReady = Serial.dtr() && Serial.availableForWrite() >= 64;
  if (usbReady) report(Serial, row == 0 || !usbConnected, now, raw, vrefRaw, m);
  usbConnected = usbReady;
  row = (row + 1) % HEADER_ROWS;
}

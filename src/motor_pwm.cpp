#include <Arduino.h>

namespace {
constexpr uint8_t POT_PIN = 6;    // Повзунок потенціометра між 3V3 і GND
constexpr uint8_t MOTOR_PIN = 4;  // Керувальний вхід транзисторного ключа
constexpr uint32_t PERIOD_US = 2000;  // 500 Гц
constexpr uint8_t ADC_BITS = 12;
constexpr uint32_t ADC_MAX = (1U << ADC_BITS) - 1;
constexpr uint32_t END_BAND = 80;  // Запас на шум біля обох країв шкали
constexpr uint32_t ADC_SPAN = ADC_MAX - 2 * END_BAND;
constexpr uint32_t START_SAMPLES = 25;
constexpr uint32_t FILTER_DIVISOR = 8;

uint32_t readHighTimeUs() {
  static uint32_t lowSamples = 0;
  static uint32_t filterSum = 0;
  const uint32_t raw = analogRead(POT_PIN);

  // Після запуску чекаємо близько 50 мс у мінімальному положенні.
  if (lowSamples < START_SAMPLES) {
    lowSamples = raw <= END_BAND ? lowSamples + 1 : 0;
    return 0;
  }

  // Експоненційне згладжування з вагою нового відліку 1/8.
  filterSum = filterSum - filterSum / FILTER_DIVISOR + raw;
  const uint32_t adc = filterSum / FILTER_DIVISOR;
  if (adc <= END_BAND) return 0;
  if (adc >= ADC_MAX - END_BAND) return PERIOD_US;
  return ((adc - END_BAND) * PERIOD_US + ADC_SPAN / 2) / ADC_SPAN;
}
}  // namespace

void setup() {
  pinMode(MOTOR_PIN, OUTPUT);
  digitalWrite(MOTOR_PIN, LOW);
  analogReadResolution(ADC_BITS);
  analogSetAttenuation(ADC_11db);
}

void loop() {
  static uint32_t cycleStartUs = micros();
  static uint32_t highUs = 0;
  static uint32_t nextHighUs = 0;
  static bool sampled = false;
  static bool outputHigh = false;

  uint32_t phaseUs = micros() - cycleStartUs;
  if (phaseUs >= PERIOD_US) {
    // Зберігаємо сітку часу навіть після пропущених періодів.
    cycleStartUs += (phaseUs / PERIOD_US) * PERIOD_US;
    phaseUs %= PERIOD_US;
    highUs = nextHighUs;
    sampled = false;
  }

  // Початок періоду — HIGH, решта (PERIOD_US - highUs) — LOW.
  const bool high = phaseUs < highUs;
  if (high != outputHigh) {
    digitalWrite(MOTOR_PIN, high ? HIGH : LOW);
    outputHigh = high;
  }

  // Читаємо АЦП раз за період, коли до наступного фронту є запас часу.
  const uint32_t phaseEndUs = high ? highUs : PERIOD_US;
  if (!sampled && phaseEndUs - phaseUs >= PERIOD_US / 4) {
    nextHighUs = readHighTimeUs();
    sampled = true;
  }
}

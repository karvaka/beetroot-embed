#pragma once

#include <math.h>
#include <stdint.h>

namespace pot {
constexpr uint16_t ADC_MAX = (1U << 12) - 1;
constexpr float NOMINAL_MV = 3300.0f;

struct Measurement {
  float manualMv;
  float vddaMv;
  float calibratedMv;
  float errorPct;
};

// Обидві напруги обчислюємо з одного відліку повзунка.
inline Measurement calculate(uint16_t raw, float vrefRaw, uint16_t factoryRaw,
                             float factoryMv) {
  const float fraction = static_cast<float>(raw) / ADC_MAX;
  const float manual = fraction * NOMINAL_MV;
  if (factoryRaw == 0 || factoryRaw >= ADC_MAX ||
      !(vrefRaw > 0 && vrefRaw < ADC_MAX)) {
    return {manual, NAN, NAN, NAN};
  }

  // Відлік внутрішнього джерела обернено пропорційний до VDDA.
  const float vdda = factoryMv * factoryRaw / vrefRaw;
  const float calibrated = fraction * vdda;
  const float error = calibrated > 0
      ? 100.0f * fabsf(manual - calibrated) / calibrated
      : NAN;
  return {manual, vdda, calibrated, error};
}
}  // namespace pot

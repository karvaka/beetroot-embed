#pragma once

#include <stdint.h>

namespace ldr {
constexpr uint16_t WINDOW_SIZE = 10;
constexpr uint16_t THRESHOLD_DARK = 600;
constexpr uint16_t THRESHOLD_LIGHT = 1200;
static_assert(WINDOW_SIZE > 0, "Вікно SMA має містити хоча б один відлік");
static_assert(0 < THRESHOLD_DARK && THRESHOLD_DARK < THRESHOLD_LIGHT &&
              THRESHOLD_LIGHT < 4095, "Перевірте пороги 12-бітного АЦП");

class LightSwitch {
 public:
  void add(uint16_t raw) {
    // Кільцевий буфер дає змогу оновити суму за один крок.
    sum_ -= samples_[next_];
    samples_[next_] = raw;
    sum_ += raw;
    next_ = (next_ + 1) % WINDOW_SIZE;
    if (count_ < WINDOW_SIZE) ++count_;

    // До заповнення вікна світлодіод залишається вимкненим.
    if (!ready()) return;
    const float sma = average();
    if (sma < THRESHOLD_DARK) ledOn_ = true;
    else if (sma > THRESHOLD_LIGHT) ledOn_ = false;
    // Між порогами та на самих порогах стан зберігається.
  }

  float average() const {
    return count_ ? static_cast<float>(sum_) / count_ : 0.0f;
  }

  bool ready() const { return count_ == WINDOW_SIZE; }
  bool ledOn() const { return ledOn_; }

 private:
  uint16_t samples_[WINDOW_SIZE]{};
  uint32_t sum_ = 0;
  uint16_t next_ = 0;
  uint16_t count_ = 0;
  bool ledOn_ = false;
};
}

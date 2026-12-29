#pragma once

#include <stdint.h>

namespace debounce {
constexpr uint32_t BLOCK_US = 50000;
constexpr uint32_t STABLE_US = 15000;
constexpr uint32_t POLL_US = 5000;

class TimeFilter {
 public:
  bool falling(uint32_t nowUs) {
    const bool accept = !seen_ || nowUs - lastUs_ >= BLOCK_US;
    lastUs_ = nowUs;  // Відлік від кожного IRQ, включно з відхиленим.
    seen_ = true;
    return accept;
  }

 private:
  uint32_t lastUs_ = 0;
  bool seen_ = false;
};

// Спільна машина станів для IRQ з перевіркою рівня та опитування.
class StateFilter {
 public:
  void signal() { pending_ = true; }

  bool update(uint32_t nowUs, bool pressed) {
    // Навіть якщо loop() пропустив короткий HIGH, новий спад
    // означає, що попередня перевірка стабільності перервалася.
    if (pending_) {
      pending_ = false;
      if (phase_ == Phase::CheckRelease) phase_ = Phase::Held;
      if (phase_ == Phase::Released || phase_ == Phase::CheckPress) {
        phase_ = Phase::CheckPress;
        sinceUs_ = nowUs;
      }
    }

    switch (phase_) {
      case Phase::Released:
        break;
      case Phase::CheckPress:
        if (!pressed) {
          phase_ = Phase::Released;
        } else if (nowUs - sinceUs_ >= STABLE_US) {
          phase_ = Phase::Held;
          return true;
        }
        break;
      case Phase::Held:
        if (!pressed) {
          phase_ = Phase::CheckRelease;
          sinceUs_ = nowUs;
        }
        break;
      case Phase::CheckRelease:
        if (pressed) phase_ = Phase::Held;
        else if (nowUs - sinceUs_ >= STABLE_US) phase_ = Phase::Released;
        break;
    }
    return false;
  }

 private:
  enum class Phase { Released, CheckPress, Held, CheckRelease };
  Phase phase_ = Phase::Released;
  uint32_t sinceUs_ = 0;
  bool pending_ = false;
};

class PollFilter {
 public:
  bool update(uint32_t nowUs, bool pressed) {
    if (pressed && !previous_) filter_.signal();  // Спад між сусідніми відліками.
    previous_ = pressed;
    return filter_.update(nowUs, pressed);
  }

 private:
  StateFilter filter_;
  bool previous_ = false;
};
}  // namespace debounce

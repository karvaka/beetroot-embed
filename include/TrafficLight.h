#pragma once

#include <stdint.h>

namespace traffic {
enum class State : uint8_t { Green, FlashingGreen, Yellow, Red, RedYellow, FlashingYellow };

struct Lights {
  State state;
  bool red;
  bool yellow;
  bool green;
};

class TrafficLight {
 public:
  void begin(uint32_t nowMs) {
    flashingYellow_ = false;
    startMs_ = nowMs;
  }

  bool isFlashingYellow() const { return flashingYellow_; }

  void setFlashingYellow(bool enabled, uint32_t nowMs) {
    if (enabled == flashingYellow_) return;
    flashingYellow_ = enabled;
    startMs_ = nowMs;
  }

  Lights update(uint32_t nowMs) {
    // Беззнакова різниця зберігає інтервал при переповненні millis().
    const uint32_t period = flashingYellow_ ? BLINK_MS : CYCLE_MS;
    const uint32_t elapsed = nowMs - startMs_;
    const uint32_t t = elapsed % period;
    if (elapsed >= period) startMs_ = nowMs - t;

    if (flashingYellow_) {
      return {State::FlashingYellow, false, t < HALF_BLINK_MS, false};
    }

    // Після назви стану вказані рівні червоного, жовтого й зеленого.
    if (t < GREEN_MS) return {State::Green, false, false, true};
    if (t < YELLOW_START_MS) {
      // Зелений уже світився, тому перше блимання починаємо з паузи.
      const bool on = (t - GREEN_MS) % BLINK_MS >= HALF_BLINK_MS;
      return {State::FlashingGreen, false, false, on};
    }
    if (t < RED_START_MS) return {State::Yellow, false, true, false};
    if (t < RED_YELLOW_START_MS) return {State::Red, true, false, false};
    return {State::RedYellow, true, true, false};
  }

 private:
  static constexpr uint32_t GREEN_MS = 5000;
  static constexpr uint32_t HALF_BLINK_MS = 500;
  static constexpr uint32_t GREEN_FLASHES = 3;
  static constexpr uint32_t YELLOW_MS = 2000;
  static constexpr uint32_t RED_MS = 5000;
  static constexpr uint32_t RED_YELLOW_MS = 2000;

  static constexpr uint32_t BLINK_MS = 2 * HALF_BLINK_MS;
  static constexpr uint32_t YELLOW_START_MS = GREEN_MS + GREEN_FLASHES * BLINK_MS;
  static constexpr uint32_t RED_START_MS = YELLOW_START_MS + YELLOW_MS;
  static constexpr uint32_t RED_YELLOW_START_MS = RED_START_MS + RED_MS;
  static constexpr uint32_t CYCLE_MS = RED_YELLOW_START_MS + RED_YELLOW_MS;

  uint32_t startMs_ = 0;
  bool flashingYellow_ = false;
};
}

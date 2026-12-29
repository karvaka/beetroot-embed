#include "LdrSwitch.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>

#ifdef NDEBUG
#error "Увімкніть перевірки assert для тесту датчика світла"
#endif

namespace {
using ldr::LightSwitch;

void checkWindow() {
  LightSwitch light;
  assert(!light.ready() && !light.ledOn() && light.average() == 0);
  // Для відліків 1, 2, ... середнє дорівнює півсумі країв вікна.
  for (uint16_t i = 1; i <= 50; ++i) {
    light.add(i);
    const int first = i <= 10 ? 1 : i - 9;
    assert(light.average() == (first + i) / 2.0f);
    assert(light.ready() == (i >= 10));
    assert(light.ledOn() == (i >= 10));
  }
}

void checkSwitch() {
  LightSwitch light;
  constexpr uint16_t dark = ldr::THRESHOLD_DARK;
  constexpr uint16_t bright = ldr::THRESHOLD_LIGHT;
  constexpr uint16_t middle = 850;
  auto hold = [&](uint16_t raw, bool on) {
    for (int i = 0; i < 10; ++i) {
      light.add(raw);
      assert(light.ledOn() == on);
    }
  };
  for (int cycle = 0; cycle < 3; ++cycle) {
    // На самих порогах зберігаємо стан, а перетин на 0,1 вже діє.
    hold(dark, false);
    light.add(dark - 1);
    assert(std::fabs(light.average() - (dark - 0.1f)) < 0.001f && light.ledOn());
    hold(dark, true);
    hold(middle, true);
    light.add(4095);
    assert(light.average() == 1174.5f && light.ledOn());
    hold(middle, true);
    assert(light.average() == middle);
    hold(bright, true);
    light.add(bright + 1);
    assert(std::fabs(light.average() - (bright + 0.1f)) < 0.001f && !light.ledOn());
    hold(bright, false);
    hold(middle, false);
    light.add(0);
    assert(light.average() == 765 && !light.ledOn());
    // Окремі сирі значення перетинають обидва пороги, середнє залишається між ними.
    for (int i = 0; i < 30; ++i) {
      light.add(i % 2 ? dark - 10 : bright + 10);
      assert(!light.ledOn());
    }
    hold(middle, false);
  }
}
}

int main() {
  checkWindow();
  checkSwitch();
  std::puts("Перевірено запуск, ковзне середнє, гістерезис, шум та викиди");
}

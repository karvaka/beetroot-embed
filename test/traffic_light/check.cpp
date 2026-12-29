#include "TrafficLight.h"
#include <cassert>
#include <cstdint>
#include <cstdio>

#ifdef NDEBUG
#error "Увімкніть перевірки assert для тесту світлофора"
#endif

namespace {
using traffic::State;
using traffic::TrafficLight;

void check(traffic::Lights lights, State state, bool red, bool yellow, bool green) {
  assert(lights.state == state);
  assert(lights.red == red && lights.yellow == yellow && lights.green == green);
}

void checkCycle(uint32_t start) {
  TrafficLight light;
  light.begin(start);
  // Перевіряємо початок і останню мілісекунду кожного інтервалу.
  auto span = [&](uint32_t from, uint32_t until, State state, bool r, bool y, bool g) {
    check(light.update(start + from), state, r, y, g);
    check(light.update(start + until - 1), state, r, y, g);
  };
  span(0, 5000, State::Green, false, false, true);
  for (uint32_t t = 5000; t < 8000; t += 1000) {
    span(t, t + 500, State::FlashingGreen, false, false, false);
    span(t + 500, t + 1000, State::FlashingGreen, false, false, true);
  }
  span(8000, 10000, State::Yellow, false, true, false);
  span(10000, 15000, State::Red, true, false, false);
  span(15000, 17000, State::RedYellow, true, true, false);
  check(light.update(start + 17000), State::Green, false, false, true);
  // Пропустили кілька циклів між викликами.
  check(light.update(start + 4 * 17000 + 8000), State::Yellow, false, true, false);
}

void checkMode(uint32_t start) {
  TrafficLight light;
  light.begin(start - 11000);
  check(light.update(start), State::Red, true, false, false);
  light.setFlashingYellow(true, start);
  check(light.update(start), State::FlashingYellow, false, true, false);
  light.setFlashingYellow(true, start + 499);  // Повторна команда не скидає фазу.
  check(light.update(start + 499), State::FlashingYellow, false, true, false);
  check(light.update(start + 500), State::FlashingYellow, false, false, false);
  check(light.update(start + 999), State::FlashingYellow, false, false, false);
  check(light.update(start + 1000), State::FlashingYellow, false, true, false);
  check(light.update(start + 35500), State::FlashingYellow, false, false, false);
  light.setFlashingYellow(false, start + 36000);
  check(light.update(start + 36000), State::Green, false, false, true);
  light.setFlashingYellow(false, start + 40000);
  check(light.update(start + 41000), State::FlashingGreen, false, false, false);
}
}

int main() {
  checkCycle(0);
  checkCycle(UINT32_MAX - 5249);
  checkMode(12000);
  checkMode(UINT32_MAX - 249);
  std::puts("Перевірено цикл, миготіння, зміну режимів і переповнення millis()");
}

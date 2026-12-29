// Команди для запуску тестів наведено у звіті про усунення брязкоту.
#include "Debounce.h"
#include <cassert>
#include <cstdint>
#include <cstdio>

#ifdef NDEBUG
#error "Увімкніть перевірки assert для тестів фільтрації"
#endif

namespace {
void checkTime(uint32_t start) {
  debounce::TimeFilter filter;
  assert(filter.falling(start));
  assert(!filter.falling(start + 49999));
  // Відлік почався заново від попереднього IRQ, навіть якщо його відхилено.
  assert(!filter.falling(start + 50000));
  assert(filter.falling(start + 100000));
  assert(!filter.falling(start + 100000));
}

void falling(debounce::StateFilter &filter) { filter.signal(); }
void falling(debounce::PollFilter &) {}  // Опитування без IRQ.

template <typename Filter>
void checkLevels(uint32_t now) {
  Filter filter;
  bool previous = false;
  // Чотири відліки з кроком 5 мс охоплюють рівно 15 мс.
  auto hold = [&](bool pressed, int samples, bool countOnLast) {
    if (pressed && !previous) falling(filter);
    previous = pressed;
    for (int i = 1; i <= samples; ++i) {
      const bool counted = filter.update(now, pressed);
      assert(counted == (countOnLast && i == samples));
      now += 5000;
    }
  };

  hold(false, 1, false);
  hold(true, 2, false);   // Короткий імпульс.
  hold(false, 5, false);
  hold(true, 1, false);   // Брязкіт при замиканні.
  hold(false, 1, false);
  hold(true, 4, true);    // Перше підтверджене натискання.
  hold(true, 200, false); // Секунда утримання без повторів.
  hold(false, 2, false);  // Нестійке відпускання.
  hold(true, 8, false);   // Спад до підтвердження HIGH не дає нової дії.
  hold(false, 4, false);  // Стійке відпускання.
  hold(true, 4, true);    // Наступне натискання.
}

void checkSignal() {
  debounce::StateFilter filter;
  assert(!filter.update(0, true));
  assert(!filter.update(20000, true));  // Без FALLING події немає.
  assert(!filter.update(40000, false));
  filter.signal();
  assert(!filter.update(60000, true));
  assert(!filter.update(74999, true));
  assert(filter.update(75000, true));
}
}  // namespace

int main() {
  checkTime(0);
  checkTime(UINT32_MAX - 25000);
  checkSignal();
  // Переповнення лічильника під час підтвердження першого натискання.
  checkLevels<debounce::StateFilter>(UINT32_MAX - 55000);
  checkLevels<debounce::PollFilter>(UINT32_MAX - 55000);
  std::puts("Пройдено перевірки таймера, станів, опитування та переповнення часу");
}

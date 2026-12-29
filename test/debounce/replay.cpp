// Вхід — час у мкс та рівень D0 після фронту. Вихід — метод і час дії.
#include "Debounce.h"
#include <cstdint>
#include <iostream>
#include <vector>

struct Edge {
  uint32_t us;
  int level;
};

int main() {
  std::vector<Edge> edges;
  Edge edge;
  while (std::cin >> edge.us >> edge.level) edges.push_back(edge);
  if (edges.empty()) return 1;

  debounce::TimeFilter timer;
  debounce::StateFilter state;
  debounce::PollFilter polling;
  bool pressed = false;
  std::size_t i = 0;
  // Крок запису 1 мкс. Після останнього фронту ще 30 мс для підтвердження.
  for (uint32_t now = edges.front().us - 1; now <= edges.back().us + 30000; ++now) {
    if (i < edges.size() && edges[i].us == now) {
      pressed = edges[i++].level == 0;
      if (pressed) {
        std::cout << "raw " << now << '\n';
        if (timer.falling(now)) std::cout << "time " << now << '\n';
        state.signal();
      }
    }
    if (state.update(now, pressed)) std::cout << "state " << now << '\n';
    if (now % debounce::POLL_US == 0 && polling.update(now, pressed)) {
      std::cout << "polling " << now << '\n';
    }
  }
  return i == edges.size() ? 0 : 1;
}

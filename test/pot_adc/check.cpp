#include <cassert>
#include <cmath>
#include "PotAdc.h"

int main() {
  const auto ground = pot::calculate(0, 1500, 1500, 3300);
  assert(ground.manualMv == 0 && ground.calibratedMv == 0);
  assert(std::isnan(ground.errorPct));

  const auto full = pot::calculate(4095, 1500, 1500, 3300);
  assert(full.manualMv == 3300 && full.calibratedMv == 3300);
  assert(full.errorPct == 0);

  // За тієї самої опорної напруги зміна положення ручки не змінює масштаб.
  for (int raw = 1; raw <= 4095; ++raw) {
    const auto m = pot::calculate(raw, 1530, 1500, 3300);
    assert(std::abs(m.manualMv - raw * 3300.0 / 4095) < 0.001);
    assert(std::abs(m.calibratedMv - raw * (3300.0 / 1.02) / 4095) < 0.001);
    assert(std::abs(m.errorPct - 2.0) < 0.001);
  }
  const auto higher = pot::calculate(2048, 1481.25f, 1500, 3300);
  assert(higher.vddaMv > 3300 && std::abs(higher.errorPct - 1.25) < 0.001);

  // За відсутності калібрування залишається лише ручний розрахунок.
  const auto erased = pot::calculate(4095, 1500, 0xffff, 3300);
  assert(erased.manualMv == 3300 && std::isnan(erased.calibratedMv));
  assert(std::isnan(pot::calculate(512, 0, 1500, 3300).errorPct));
  assert(std::isnan(pot::calculate(512, 1500, 0, 3300).vddaMv));
}

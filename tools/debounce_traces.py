"""Записи D0 та математична модель RC. Усі часові мітки в мкс від початку запису."""

import csv
import math
import sys
from decimal import Decimal
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from measurements.replay import cycles


def recorded(directory, table):
    """Беремо тільки розмічені цикли, зберігаючи всі фронти й паузи між ними."""
    with (ROOT / "measurements" / directory / table).open(encoding="utf-8") as file:
        presses = []
        for row in csv.DictReader(file):
            start = int(Decimal(row["start_s"]) * 1_000_000)
            release = start + int(Decimal(row["hold_ms"]) * 1000)
            presses.append((start, release))

    # cycles() перевіряє частоту 1 МГц і читає тривалості рівнів D0 з ch.sr.
    blocks = cycles(directory, table)
    if len(presses) != 10 or len(blocks) != len(presses):
        raise ValueError(f"{directory}: очікується 10 розмічених циклів")
    edges = []
    for (start, release), block in zip(presses, blocks):
        time_us = start
        for level, duration in block:
            edges.append((time_us, level))
            time_us += duration
        if (release, 1) not in edges or not start < release < time_us:
            raise ValueError(f"{directory}: перевірте час відпускання біля {release} мкс")
    return edges, presses


def rc_edges(edges):
    """Модель ідеального ключа за цифровим D0, без вимірювання аналогової напруги."""
    pullup_ohm, series_ohm, capacitance_f = 10_000, 100, 100e-9
    # Частки VDD. Пороги 0,3 і 0,7 прийнято для моделі, на платі їх не вимірювали.
    low, high = 0.3, 0.7
    parallel = pullup_ohm * series_ohm / (pullup_ohm + series_ohm)
    # Для кожного стану кнопки задаємо усталену напругу, сталу часу в мкс і поріг.
    states = {
        0: (series_ohm / (pullup_ohm + series_ohm), parallel * capacitance_f * 1e6, low),
        1: (1.0, pullup_ohm * capacitance_f * 1e6, high),
    }
    voltage, output = 1.0, 1
    filtered = []
    for i, (start, level) in enumerate(edges):
        duration = edges[i + 1][0] - start if i + 1 < len(edges) else math.inf
        target, tau, threshold = states[level]
        # Обчислюємо перетин порога за експонентою, зберігаючи заряд між фронтами.
        if output != level:
            crossing = tau * math.log((voltage - target) / (threshold - target))
            if crossing <= duration:
                filtered.append((start + math.ceil(crossing), level))
                output = level
        voltage = target + (voltage - target) * math.exp(-duration / tau)
    return filtered


def series():
    """Назва, наявність моделі RC, фронти (час, рівень), пари (натискання, відпускання)."""
    for name, directory, table in (
        ("control", "20261226-165928", "details.csv"),
        ("fast", "20261226-165618", "fast.csv"),
    ):
        edges, presses = recorded(directory, table)
        yield name, False, edges, presses
        yield name, True, rc_edges(edges), presses


if __name__ == "__main__":
    for name, with_rc, edges, presses in series():
        falling = sum(level == 0 for _, level in edges)
        print(name, "модель RC" if with_rc else "запис D0",
              f"— {falling} спадів на {len(presses)} натискань")

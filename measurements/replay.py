"""Перевірка debounce на D0 обох записів. Запуск — python3 measurements/replay.py"""

import csv
import re
import zipfile
from configparser import ConfigParser
from decimal import Decimal
from pathlib import Path


def cycles(directory, table):
    """Повертає тривалості незмінних рівнів D0 у мкс для кожного натискання."""
    folder = Path(__file__).parent / directory
    with (folder / table).open(encoding="utf-8") as file:
        starts = [int(Decimal(r["start_s"]) * 1_000_000) for r in csv.DictReader(file)]
    with zipfile.ZipFile(folder / "ch.sr") as session:
        meta = ConfigParser()
        meta.read_string(session.read("metadata").decode())
        device = meta["device 1"]
        if (device["samplerate"], device["unitsize"], device["probe1"]) != ("1 MHz", "1", "D0"):
            raise ValueError("Очікується D0 у байтовому записі на 1 МГц")
        parts = [n for n in session.namelist() if n.startswith("logic-1-")]
        signal = bytearray()
        for name in sorted(parts, key=lambda n: int(n.rsplit("-", 1)[1])):
            signal.extend(session.read(name))
    signal = signal.translate(bytes(v & 1 for v in range(256)))
    blocks = []
    for a, b in zip(starts, starts[1:] + [len(signal)]):
        if signal[a - 1] != 1 or signal[a] != 0 or signal[b - 1] != 1:
            raise ValueError(f"Перевірити межі циклу біля {a} мкс")
        runs = re.finditer(rb"\x00+|\x01+", signal[a:b])
        blocks.append([(m[0][0], m.end() - m.start()) for m in runs])
    return blocks


def events(block, threshold):
    """Зміна стану приймається після threshold послідовних однакових відліків."""
    state = 1
    accepted = []
    for level, duration in block:
        if level != state and duration >= threshold:
            accepted.append(level)
            state = level
    return accepted


if __name__ == "__main__":
    control = cycles("20261226-165928", "details.csv")
    fast = cycles("20261226-165618", "fast.csv")
    for name, blocks in [("Контрольна", control), ("Швидка", fast), ("Разом", control + fast)]:
        minimum = next(t for t in range(1, 2001) if all(events(b, t) == [0, 1] for b in blocks))
        print(name, "— мінімум", minimum, "мкс")
    print("Поріг (мкс) | Контрольна | Швидка")
    for t in (1, 3, 31, 32, 1000, 2000):
        counts = [sum(events(b, t).count(0) for b in blocks) for blocks in (control, fast)]
        print(f"{t:11} | {counts[0]:10} | {counts[1]:6}")

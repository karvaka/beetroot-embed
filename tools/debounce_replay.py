"""Відтворення обох записів D0 через фільтри прошивки. Запуск — python3 tools/debounce_replay.py"""

import csv
import subprocess
import sys
from pathlib import Path
from statistics import mean
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
from debounce_traces import ROOT, series

METHODS = ("raw", "time", "state", "polling")


def replay(executable, edges):
    signal = "".join(f"{time} {level}\n" for time, level in edges)
    run = subprocess.run([executable], input=signal, text=True, capture_output=True, check=True)
    actions = {method: [] for method in METHODS}
    for line in run.stdout.splitlines():
        method, time = line.split()
        actions[method].append(int(time))
    return actions


def score(presses, times):
    """Перша дія до відпускання є корисною. Повтори та дії при відпусканні хибні."""
    for index, (start, release) in enumerate(presses):
        end = presses[index + 1][0] if index + 1 < len(presses) else float("inf")
        actions = [t for t in times if start <= t < end]
        hit = int(bool(actions) and actions[0] < release)
        yield dict(press=index + 1, start_us=start, release_us=release, hits=hit,
                   false_actions=len(actions) - hit, misses=1 - hit,
                   latency_us=actions[0] - start if hit else None)


def main():
    rows = []
    with TemporaryDirectory() as tmp:
        binary = Path(tmp) / "replay"
        subprocess.run(["c++", "-std=c++11", "-O2", "-Iinclude", "test/debounce/replay.cpp",
                        "-o", binary], cwd=ROOT, check=True)
        for trace, with_rc, edges, presses in series():
            source = "rc_model" if with_rc else "d0"
            for method, times in replay(binary, edges).items():
                for result in score(presses, times):
                    rows.append(dict(trace=trace, input=source, method=method, **result))

    output = ROOT / "measurements/debounce/replay.csv"
    output.parent.mkdir(exist_ok=True)
    with output.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)

    print("input     method    hits  false  misses  mean_us  min_us  max_us")
    for source in ("d0", "rc_model"):
        for method in METHODS:
            group = [r for r in rows if r["input"] == source and r["method"] == method]
            valid = [r["latency_us"] for r in group if r["hits"]]
            false = sum(r["false_actions"] for r in group)
            misses = sum(r["misses"] for r in group)
            stats = f"{mean(valid):7.2f} {min(valid):7} {max(valid):7}" if valid else "—"
            print(f"{source:9} {method:9} {len(valid):4} {false:6} {misses:7}  {stats}")


if __name__ == "__main__":
    main()

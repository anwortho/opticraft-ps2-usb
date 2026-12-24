#!/usr/bin/env python3
"""Compare two perf_sweep.py CSVs and gate on load-phase FPS."""
import argparse
import csv
from collections import defaultdict


def load(path):
    table = defaultdict(dict)
    with open(path) as handle:
        for row in csv.DictReader(handle):
            table[row["phase"]][int(row["rung"])] = row
    return table


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("baseline")
    ap.add_argument("candidate")
    ap.add_argument("--min-rung", type=int, default=1)
    ap.add_argument("--max-rung", type=int, default=4)
    ap.add_argument("--max-regression", type=float, default=0.05)
    args = ap.parse_args()

    base, cand = load(args.baseline), load(args.candidate)
    if not cand or not any(cand.values()):
        print("GATE=FAIL")
        print(" - candidate sweep produced no phase rows (boot/crash/sweep abort)")
        return 2
    failures = []
    print(f"{'phase':8s} {'rung':>4s} {'base fps':>9s} {'cand fps':>9s} {'delta':>7s} "
          f"{'base p95':>9s} {'cand p95':>9s}")
    for phase in ("load", "steady"):
        for rung in range(args.min_rung, args.max_rung + 1):
            b, c = base.get(phase, {}).get(rung), cand.get(phase, {}).get(rung)
            if not b or not c:
                continue
            bf, cf = float(b["fps"]), float(c["fps"])
            bp, cp = float(b["p95_ms"]), float(c["p95_ms"])
            delta = (cf - bf) / bf if bf else 0.0
            print(f"{phase:8s} {rung:4d} {bf:9.2f} {cf:9.2f} {delta*100:+7.1f}% "
                  f"{bp:9.2f} {cp:9.2f}")
            if delta < -args.max_regression:
                failures.append(f"{phase} rung {rung}: {delta*100:.1f}% regression")
            if cp > bp + 5.0:
                failures.append(f"{phase} rung {rung}: p95 +{cp-bp:.1f}ms")

    if failures:
        print("GATE=FAIL")
        for failure in failures:
            print(" -", failure)
    else:
        print("GATE=PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())

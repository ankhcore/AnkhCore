"""Audit a measure_roadmap.ps1 trace, including unfinished runs."""
import argparse
import csv
from datetime import datetime
from math import isfinite
from statistics import linear_regression


def summarize(rows, interval, require_hours=None, warmup=0):
    if not isfinite(warmup) or warmup < 0:
        raise ValueError("Warmup must be a nonnegative number of seconds")
    if not 1 <= interval <= 300:
        raise ValueError("Interval must match the sampler, 1 through 300 seconds")
    elapsed = cpu = gaps = continuous = longest = covered = 0
    last = None
    segments = []
    count = 0
    segment = None
    for row in rows:
        stamp = datetime.fromisoformat(row["utc"].replace("Z", "+00:00"))
        now, load, private = map(float, (row["elapsed"], row["cpuPercent"], row["privateBytes"]))
        delta = now - elapsed
        if not all(map(isfinite, (now, load, private))) or delta <= 0 or private < 0 or load < 0:
            raise ValueError("Invalid or unordered sample")
        wall = (stamp - last).total_seconds() if last else delta
        if delta > interval * 1.5 or wall <= 0 or abs(wall - delta) > 5:
            print(f"Suspect interval ending {stamp}: {delta:.1f}s elapsed, {wall:.1f}s wall")
            gaps += 1
            continuous = 0
            segment = None
        else:
            if segment is None:
                segment = (elapsed, [], [])
                segments.append(segment)
            if now - segment[0] >= warmup:
                segment[1].append(now / 3600)
                segment[2].append(private / 1048576)
            continuous += delta
            longest = max(longest, continuous)
            cpu += load * delta
            covered += delta
        elapsed, last = now, stamp
        count += 1
    if count < 2 or not covered:
        raise ValueError("Need two samples and at least one valid interval")
    print(f"{count} samples, {elapsed / 3600:.3f} h, suspect intervals: {gaps}")
    print(f"Weighted CPU excluding suspect intervals {cpu / covered:.4f}%")
    for index, (_, times, memory) in enumerate(segments, 1):
        if len(times) < 2:
            print(f"Run {index}: insufficient memory samples after warmup")
            continue
        print(f"Run {index}: {len(times)} samples after warmup, private MiB first {memory[0]:.2f}, "
              f"last {memory[-1]:.2f}, peak {max(memory):.2f}, growth {memory[-1]-memory[0]:+.2f}, "
              f"slope {linear_regression(times, memory).slope:+.3f} MiB/h")
    print(f'Longest uninterrupted run {longest / 3600:.3f} h')
    for hours in (24, 72):
        print(hours, "h continuous coverage:", "yes" if longest >= hours * 3600 else "unconfirmed")
    if require_hours is not None and longest < require_hours * 3600:
        print(f"Required {require_hours} h contiguous trace is incomplete")
        return gaps or 1
    return gaps


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace")
    parser.add_argument("--interval", type=int, required=True, help="Configured sample interval in seconds")
    parser.add_argument("--require-hours", type=int, choices=(24, 72), help="Fail on insufficient coverage as well as gaps")
    parser.add_argument("--warmup", type=float, default=0, help="Seconds to exclude from each run's memory trend")
    args = parser.parse_args()
    with open(args.trace, encoding="utf-8-sig", newline="") as stream:
        raise SystemExit(bool(summarize(csv.DictReader(stream), args.interval, args.require_hours, args.warmup)))

"""Score a single continuous race interval from OUTRUN_ROTATE_TIMING=1 logs."""
import argparse
import json
import re
from bisect import bisect_right
from math import ceil
from pathlib import Path

SECOND = 1_000_000_000
DISPLAY = re.compile(r'ROTATE_DISPLAY (\d+) (\d+) (\d+)')


def score(lines, first, last):
    if not 0 < first < last:
        raise ValueError('Specify increasing presentation IDs within one run')
    trace = {}
    for line in lines:
        match = DISPLAY.search(line)
        if not match:
            continue
        present, refresh, time = map(int, match.groups())
        if first <= present <= last:
            if present in trace:
                raise ValueError(f'Duplicate presentation record {present}')
            trace[present] = (refresh, time)
    if len(trace) != last - first + 1:
        raise ValueError('Incomplete trace. Missing presentation IDs cannot establish the minimum FPS.')
    times = []
    previous_id = previous_time = 0
    for i in range(first, last + 1):
        refresh, time = trace[i]
        if time <= previous_time or not refresh or refresh < previous_id:
            raise ValueError('Invalid display timestamp or out-of-order game refresh')
        if refresh != previous_id:
            times.append(time)
        previous_id, previous_time = refresh, time
    duration = previous_time - times[0]
    if duration < SECOND or len(times) < 2:
        raise ValueError('Need at least one full second with distinct frames')
    # Half-open at the left edge so two adjacent seconds never share the boundary frame.
    windows = [bisect_right(times, t + SECOND) - bisect_right(times, t)
               for t in range(times[0], previous_time - SECOND + 1, SECOND // 10)]
    gaps = [b - a for a, b in zip(times, times[1:])]
    if previous_time > times[-1]:
        gaps.append(previous_time - times[-1])
    gaps.sort()
    rate = (len(times) - 1) * SECOND / duration
    return dict(seconds=duration / SECOND, unique=len(times), repeats=len(trace) - len(times),
                displayed_fps=rate, slowest_second=min(windows), windows=len(windows),
                p95_ms=gaps[ceil(.95 * len(gaps)) - 1] / 1e6, worst_ms=max(gaps) / 1e6,
                percent_within_34ms=bisect_right(gaps, 34_000_000) * 100 / len(gaps),
                interval_meets_30=(rate >= 30 and min(windows) >= 30))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('first', type=int)
    parser.add_argument('last', type=int)
    args = parser.parse_args()
    with args.log.open(errors='replace') as lines:
        print(json.dumps(score(lines, args.first, args.last), indent=2))

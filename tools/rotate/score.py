"""Score a single continuous race interval from OUTRUN_ROTATE_TIMING=1 logs."""
import argparse
import json
import re
from bisect import bisect_right
from math import ceil
from pathlib import Path

SECOND = 1_000_000_000
DISPLAY = re.compile(r'ROTATE_DISPLAY (\d+) (\d+) (\d+)')


def surface_check(actual, snapshots):
    """Compare the driver's actualPresentTime to SurfaceFlinger's second column."""
    layer = set()
    for snapshot in snapshots:
        for line in snapshot.splitlines():
            fields = line.split()
            if len(fields) != 3:
                continue
            timestamp = int(fields[1])
            if 0 < timestamp < 2**63 - 1:
                layer.add(timestamp)
    if not layer:
        raise ValueError('No valid SurfaceFlinger latency data for the game layer')
    start = max(min(layer), min(actual))
    end = min(max(layer), max(actual))
    if end <= start:
        raise ValueError('No overlap between the log and SurfaceFlinger capture')
    driver = {t for t in actual if start <= t <= end}
    screen = {t for t in layer if start <= t <= end}
    return dict(seconds=(end - start) / SECOND, matches=len(driver & screen),
                driver_only=len(driver - screen), surface_only=len(screen - driver),
                full_coverage=driver == screen and len(driver) == len(actual))


def score(lines, first, last, snapshots=None):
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
    skipped = last - first + 1 - len(trace)
    if first not in trace or last not in trace or (skipped and snapshots is None):
        raise ValueError('Incomplete trace. Missing presentation IDs cannot establish the minimum FPS.')
    times = []
    previous_id = previous_time = previous_present = 0
    for i in sorted(trace):
        refresh, time = trace[i]
        if time <= previous_time or not refresh or refresh < previous_id:
            raise ValueError('Invalid display timestamp or out-of-order game refresh')
        # A mailbox submission can be superseded before scanout. Only accept
        # an ID gap between adjacent 60 Hz refreshes, with independent
        # confirmation of *all* timestamps below. Never infer a frame.
        if previous_present and i != previous_present + 1 and time - previous_time > 17_500_000:
            raise ValueError('Missing presentation ID across more than one display refresh')
        previous_present = i
        if refresh != previous_id:
            times.append(time)
        previous_id, previous_time = refresh, time
    duration = previous_time - times[0]
    if duration < SECOND or len(times) < 2:
        raise ValueError('Need at least one full second with distinct frames')
    # Half-open at the left edge so two adjacent seconds never share the boundary frame.
    windows = [bisect_right(times, t + SECOND) - bisect_right(times, t)
               for t in range(times[0], previous_time - SECOND + 1, SECOND // 10)]
    # Keep the 100 ms grid for comparing runs. The count can only fall
    # when a distinct frame exits on the left. Check every such boundary
    # as well, including when a repeated final frame extends the trace.
    exact, at = min((bisect_right(times, t + SECOND) - i - 1, t)
                    for i, t in enumerate(times) if t <= previous_time - SECOND)
    gaps = [b - a for a, b in zip(times, times[1:])]
    if previous_time > times[-1]:
        gaps.append(previous_time - times[-1])
    gaps.sort()
    rate = (len(times) - 1) * SECOND / duration
    result = dict(seconds=duration / SECOND, unique=len(times), repeats=len(trace) - len(times),
                skipped_present_ids=skipped,
                displayed_fps=rate, slowest_second=min(windows), windows=len(windows),
                slowest_start_s=windows.index(min(windows)) / 10,
                exact_low=exact, exact_start_s=(at - times[0]) / SECOND,
                windows_below_30=sum(n < 30 for n in windows),
                windows_at_least_60=sum(n >= 60 for n in windows),
                p95_ms=gaps[ceil(.95 * len(gaps)) - 1] / 1e6, worst_ms=max(gaps) / 1e6,
                percent_within_34ms=bisect_right(gaps, 34_000_000) * 100 / len(gaps),
                interval_meets_30=(rate >= 30 and exact >= 30))
    if snapshots is not None:
        result['surface'] = surface_check([t for _, t in trace.values()], snapshots)
        if skipped and not result['surface']['full_coverage']:
            raise ValueError('Missing presentation ID without complete SurfaceFlinger confirmation')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('first', type=int)
    parser.add_argument('last', type=int)
    parser.add_argument('--surface', type=Path, help='Directory with layer*.tsv dumps from SurfaceFlinger --latency')
    args = parser.parse_args()
    with args.log.open(errors='replace') as lines:
        snapshots = None if args.surface is None else (f.read_text() for f in args.surface.glob('layer*.tsv'))
        print(json.dumps(score(lines, args.first, args.last, snapshots), indent=2))

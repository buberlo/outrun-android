"""Score every uninterrupted race attempt in a Rotate capture, including timeouts."""
import argparse
import json
import re
from bisect import bisect_left, bisect_right
from datetime import timedelta
from pathlib import Path

from palm import wall
from score import DISPLAY, score


def attempts(lines):
    """Include a guard on both sides because Vulkan reports past presentations."""
    start = None
    events = []
    stamps, ids = [], []
    for line in lines:
        if match := DISPLAY.search(line):
            stamps.append(wall(line))
            ids.append(int(match[1]))
        elif 'ROTATE_DRIVING start ' in line:
            if start is not None:
                raise ValueError('Nested driving intervals')
            start = wall(line)
            stages = []
            outcome = None
        elif 'ROTATE_DRIVING end ' in line:
            if start is None or not outcome:
                raise ValueError('Expected an uninterrupted race ending at the menus or ranking')
            events.append((start, wall(line), stages, outcome))
            start = None
        elif start is not None:
            if 'Game: screen pause' in line:
                raise ValueError('Pause during race')
            if 'Game: stage ' in line:
                stages.append(line.partition('Game: stage ')[2])
            if match := re.search(r'Game: race \d+ end \(.*?\): (.*)', line):
                outcome = match[1]
    if start is not None or not events:
        raise ValueError('Need a complete capture through the end of each attempt')
    if not stamps or not all(a <= b for a, b in zip(stamps, stamps[1:])):
        raise ValueError('Missing or unordered display log')
    guard = timedelta(milliseconds=250)
    for start, end, stages, outcome in events:
        a = bisect_right(stamps, start - guard) - 1
        b = bisect_left(stamps, end + guard)
        if a < 0 or b >= len(ids) or end <= start:
            raise ValueError('Missing presentations around a driving boundary')
        yield dict(first=ids[a], last=ids[b], marker_seconds=(end - start).total_seconds(),
                   stages=stages, outcome=outcome)


def report(folder):
    lines = (folder / 'race.log').read_text(errors='replace').splitlines()
    shots = [f.read_text() for f in folder.glob('layer*.tsv')]
    runs = []
    for attempt in attempts(lines):
        result = score(lines, attempt['first'], attempt['last'], shots)
        if not result['surface']['full_coverage']:
            raise ValueError('Full SurfaceFlinger match required for every attempt')
        if result['seconds'] < attempt['marker_seconds']:
            raise ValueError('Presentation trace shorter than driving markers')
        runs.append({**attempt, **result})
    return dict(attempts=runs, lowest_fps=min(r['exact_low'] for r in runs),
                driving_seconds=sum(r['marker_seconds'] for r in runs),
                intervals_meet_30=all(r['interval_meets_30'] for r in runs))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    print(json.dumps(report(parser.parse_args().capture), indent=2))

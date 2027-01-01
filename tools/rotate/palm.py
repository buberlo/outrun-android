"""Reproduce the 87 s Palm Beach to Bay Area comparison from a private capture."""
import argparse
import json
from datetime import datetime, timedelta
from pathlib import Path

from score import DISPLAY, SECOND, score


# Length of the original reference capture in nanoseconds.
REFERENCE_NS = 87_108_970_668


def wall(line):
    return datetime.fromisoformat(line[1:line.index(']')])


def bounds(lines):
    # The original timing runs used the log clock to exclude the grid,
    # then actual presentation times for the interval and every FPS metric.
    start = first = end = gate = None
    for line in lines:
        if "Game: stage 1 'Palm Beach'" in line:
            if start is not None:
                raise ValueError('Use a capture of one race')
            start = wall(line) + timedelta(seconds=7.52)
        if start is None:
            continue
        if first is not None and ('Game: screen ' in line or 'ROTATE_DRIVING end' in line):
            raise ValueError('Driving was interrupted')
        if "Game: stage 2 'Bay Area'" in line and 'route L,' in line:
            gate = line.partition('route L, race ')[2].strip()
        match = DISPLAY.search(line)
        if not match:
            continue
        present, _, stamp = map(int, match.groups())
        if first is None:
            if wall(line) < start:
                continue
            first, begin = present, stamp
        if stamp - begin <= REFERENCE_NS:
            last, end = present, stamp
        else:
            break
    if not gate or end is None or end - begin < 87 * SECOND:
        raise ValueError('Incomplete run. Need the left fork and 87 s of presentations after the grid.')
    return first, last, gate


def comparison(folder):
    lines = (folder / 'race.log').read_text(errors='replace').splitlines()
    first, last, gate = bounds(lines)
    shots = (f.read_text() for f in folder.glob('layer*.tsv'))
    result = score(lines, first, last, shots)
    if not result['surface']['full_coverage']:
        raise ValueError('SurfaceFlinger did not independently verify the full interval')
    return dict(first=first, last=last, bay_area_clock=gate, **result)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    print(json.dumps(comparison(parser.parse_args().capture), indent=2))

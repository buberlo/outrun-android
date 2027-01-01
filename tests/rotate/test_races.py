import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'rotate'))
from races import attempts, report


def example(minute, fps):
    base = minute * 60
    result = []
    layer = []
    for i in range(3 * fps + 1):
        ms = i * 1000 // fps
        stamp = f'[2027-01-01 00:{minute:02d}:{ms // 1000:02d}.{ms % 1000:03d}] '
        if i == fps // 2:
            result.append(stamp + 'ROTATE_DRIVING start 0.02')
        if i == fps * 5 // 2:
            result.append(stamp + 'Game: race 1 end (back to menus): reached stage 2, no goal, race 0:02.00')
            result.append(stamp + 'ROTATE_DRIVING end -1.0')
        ns = base * 10**9 + i * 10**9 // fps
        seq = base * 60 + i
        result.append(stamp + f'ROTATE_DISPLAY {seq} {seq} {ns}')
        layer.append(f'0 {ns} 0')
    return result, layer


class Races(unittest.TestCase):
    def test_slow_second_attempt(self):
        a, one = example(1, 40)
        b, two = example(2, 20)
        with TemporaryDirectory() as temp:
            root = Path(temp)
            (root / 'race.log').write_text('\n'.join(a + b))
            layer = root / 'layer0.tsv'
            layer.write_text('\n'.join(one))
            with self.assertRaises(ValueError):
                report(root)
            layer.write_text('\n'.join(one + two))
            result = report(root)
            self.assertEqual(result['driving_seconds'], 4)
            self.assertEqual(result['lowest_fps'], 20)
            self.assertFalse(result['intervals_meet_30'])
            self.assertEqual([r['exact_low'] for r in result['attempts']], [40, 20])
            self.assertIn('no goal', result['attempts'][0]['outcome'])

    def test_reject_incomplete_or_interrupted(self):
        run, _ = example(1, 40)
        for lines in ([], run[17:], run[:-17], run[:-30], run[:25] + run,
                      run[:50] + ['Game: screen pause'] + run[50:],
                      [line for line in run if 'Game: race' not in line]):
            with self.assertRaises(ValueError):
                list(attempts(lines))


if __name__ == '__main__':
    unittest.main()

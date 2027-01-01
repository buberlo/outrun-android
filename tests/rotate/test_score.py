import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'rotate'))
from score import score, SECOND


def trace(step=1):
    return [f'log ROTATE_DISPLAY {i+1} {i//step+1} {SECOND+i*SECOND//60}' for i in range(121)]


class Scoring(unittest.TestCase):
    def test_smooth(self):
        result = score(trace(), 1, 121)
        self.assertEqual(result['slowest_second'], 60)
        self.assertEqual(result['windows'], 11)
        self.assertEqual(result['windows_at_least_60'], 11)
        self.assertEqual(result['windows_below_30'], 0)
        self.assertTrue(result['interval_meets_30'])

    def test_sustained_dip(self):
        # A fast first second cannot cover a stall at the end.
        lines = trace()[:61]
        lines += [f'log ROTATE_DISPLAY {62+i} 61 {2*SECOND+(i+1)*SECOND//60}' for i in range(60)]
        result = score(lines, 1, 121)
        self.assertEqual(result['slowest_start_s'], 1.0)
        self.assertEqual(result['slowest_second'], 0)
        self.assertEqual(result['windows_below_30'], 5)
        self.assertEqual(result['windows_at_least_60'], 1)
        self.assertFalse(result['interval_meets_30'])

    def test_repeated(self):
        result = score(trace(2), 1, 121)
        self.assertEqual(result['repeats'], 60)
        self.assertEqual(result['displayed_fps'], 30)
        self.assertEqual(result['percent_within_34ms'], 100)
        self.assertFalse(score(trace(3), 1, 121)['interval_meets_30'])

    def test_dip_between_grid_points(self):
        lines = [f'ROTATE_DISPLAY {i+1} {i+1} {SECOND+i*SECOND//30}' for i in range(61)]
        lines[31] = f'ROTATE_DISPLAY 32 32 {2*SECOND+50_000_000}'
        result = score(lines, 1, 61)
        self.assertEqual(result['slowest_second'], 30)
        self.assertEqual(result['exact_low'], 29)
        self.assertAlmostEqual(result['exact_start_s'], 1 / 30)
        self.assertFalse(result['interval_meets_30'])

    def test_stall(self):
        lines = trace()
        for i in range(20, 60):
            lines[i] = f'ROTATE_DISPLAY {i+1} 20 {SECOND+i*SECOND//60}'
        result = score(lines, 1, 121)
        self.assertGreater(result['displayed_fps'], 30)
        self.assertFalse(result['interval_meets_30'])
        self.assertGreater(result['worst_ms'], 500)

    def test_drop(self):
        with self.assertRaises(ValueError):
            score(trace()[1:], 1, 121)
        with self.assertRaises(ValueError):
            score(trace()+trace(), 1, 121)

    def test_surface(self):
        samples = [f"0 {line.split()[-1]} 0" for line in trace()]
        shots = ["16666667\n0 0 0\n0 9223372036854775807 0",
                 "\n".join(samples[:70]), "\n".join(samples[60:])]
        result = score(trace(2), 1, 121, shots)
        self.assertEqual(result['surface']['matches'], 121)
        self.assertTrue(result['surface']['full_coverage'])
        self.assertEqual(result['unique'], 61)

    def test_mailbox_requires_independent_confirmation(self):
        lines = [f'ROTATE_DISPLAY {i + 1 + (i >= 30)} {i + 1} {SECOND+i*SECOND//60}'
                 for i in range(121)]
        samples = [f"0 {line.split()[-1]} 0" for line in lines]
        result = score(lines, 1, 122, samples)
        self.assertEqual(result['skipped_present_ids'], 1)
        self.assertEqual(result['unique'], 121)
        self.assertEqual(result['exact_low'], 60)
        with self.assertRaises(ValueError):
            score(lines, 1, 122)
        with self.assertRaises(ValueError):
            score(lines, 1, 122, samples[1:])
        with self.assertRaises(ValueError):
            score(lines, 1, 122, samples + ['0 1499999999 0'])
        with self.assertRaises(ValueError):
            score(lines[:30]+lines[31:], 1, 122, samples[:30]+samples[31:])

    def test_partial_surface(self):
        samples = [f"0 {line.split()[-1]} 0" for line in trace()]
        samples[50] = f"0 {SECOND + 1} 0"
        result = score(trace(), 1, 121, ["\n".join(samples[:100])])
        self.assertFalse(result['surface']['full_coverage'])
        self.assertEqual(result['surface']['driver_only'], 1)
        self.assertEqual(result['surface']['surface_only'], 1)
        with self.assertRaises(ValueError):
            score(trace(), 1, 121, ["0 7 0"])
        with self.assertRaises(ValueError):
            score(trace(), 1, 121, [])


if __name__ == '__main__':
    unittest.main()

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
        self.assertTrue(result['interval_meets_30'])

    def test_repeated(self):
        result = score(trace(2), 1, 121)
        self.assertEqual(result['repeats'], 60)
        self.assertEqual(result['displayed_fps'], 30)
        self.assertEqual(result['percent_within_34ms'], 100)
        self.assertFalse(score(trace(3), 1, 121)['interval_meets_30'])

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


if __name__ == '__main__':
    unittest.main()

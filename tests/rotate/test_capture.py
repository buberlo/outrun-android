import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'rotate'))
from capture import split_sample


class LatencyCapture(unittest.TestCase):
    def test_pending_and_unordered_frames(self):
        data = '16666667\n0 0 0\n1 420 300\n2 410 370\n3 9223372036854775807 400\n'
        counters = '120.25 420.00\nSwapFree: 913021 kB\npswpin 4628\n'
        self.assertEqual(split_sample(data+'ROTATE_PAGES\n'+counters), (data, 420, counters))

    def test_empty_layer_with_live_counters(self):
        with self.assertRaises(RuntimeError):
            split_sample('\nROTATE_PAGES\n150.00 400.00\npswpin 6000\n')


if __name__ == '__main__':
    unittest.main()

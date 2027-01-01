import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'rotate'))
from palm import bounds


class PalmBeach(unittest.TestCase):
    def setUp(self):
        self.lines = [
            "[2027-01-01 23:59:54.000] Game: stage 1 'Palm Beach' (BEAC)",
            "[2027-01-02 00:00:01.519] ROTATE_DISPLAY 1 1 900000000",
            "[2027-01-02 00:00:01.520] ROTATE_DISPLAY 2 2 1000000000",
            "[2027-01-02 00:01:23.000] Game: stage 2 'Bay Area' (SANF) route L, race 1:21.40",
            "[2027-01-02 00:01:28.620] ROTATE_DISPLAY 3 3 88100000000",
            "[2027-01-02 00:01:28.645] ROTATE_DISPLAY 4 4 88125000000",
        ]

    def test_selection_across_midnight(self):
        self.assertEqual(bounds(self.lines), (2, 3, '1:21.40'))

    def test_incomplete_or_wrong_section(self):
        for run in ([], self.lines[:-2], self.lines[1:], self.lines[:3] + self.lines[4:],
                    self.lines[:3] + ['Game: screen pause'] + self.lines[3:]):
            with self.assertRaises(ValueError):
                bounds(run)


if __name__ == '__main__':
    unittest.main()

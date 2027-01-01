import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'rotate'))
from capture import capture, split_sample


class LatencyCapture(unittest.TestCase):
    def test_pending_and_unordered_frames(self):
        data = '16666667\n0 0 0\n1 420 300\n2 410 370\n3 9223372036854775807 400\n'
        counters = '120.25 420.00\nSwapFree: 913021 kB\npswpin 4628\n'
        self.assertEqual(split_sample(data+'ROTATE_PAGES\n'+counters), (data, 420, counters))

    def test_empty_layer_with_live_counters(self):
        with self.assertRaises(RuntimeError):
            split_sample('\nROTATE_PAGES\n150.00 400.00\npswpin 6000\n')


    @patch('capture.time.sleep')
    @patch('capture.subprocess.check_output')
    def test_end_marker_and_two_additional_samples(self, command, sleep):
        counts = iter(['0', '1'])

        def reply(args, **kwargs):
            cmd = args[-1]
            if 'ro.product.model' in cmd:
                return 'RG Rotate'
            if '--list' in cmd:
                return 'SurfaceView[outrun.recomp/outrun.recomp.Game](BLAST)#123'
            if 'ls -t' in cmd:
                return 'logs/outrun_1.log'
            if '--latency' in cmd:
                return '0 1000 0\nROTATE_PAGES\n'
            if 'grep -c' in cmd:
                return next(counts)
            if 'cat logs/' in cmd:
                return 'ROTATE_DRIVING end -1\nROTATE_DISPLAY 1 1 1000'
            return ''
        command.side_effect = reply
        with TemporaryDirectory() as temp:
            folder = Path(temp) / 'capture'
            capture('serial', 30, folder, attempts=1)
            self.assertEqual(len(list(folder.glob('layer*.tsv'))), 4)
            self.assertTrue((folder / 'race.log').exists())


if __name__ == '__main__':
    unittest.main()

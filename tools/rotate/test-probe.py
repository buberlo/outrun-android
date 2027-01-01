"""Install and exercise only the independent SDL/Vulkan smoke test on an awake Rotate."""
import argparse
import os
import struct
import subprocess
import time
from pathlib import Path

PACKAGE = 'outrun.rotate.check'
EXPECTED = ((255, 64, 33), (32, 204, 224), (255, 159, 16), (143, 229, 112))


def check(raw):
    width, height, fmt = struct.unpack_from('<III', raw)
    if (width, height) != (720, 720) or fmt not in (1, 2):
        raise ValueError(f'Unexpected surface {width}x{height}, format {fmt}')
    offset = len(raw) - width * height * 4
    if offset not in (12, 16):
        raise ValueError('Truncated or unsupported screencap')
    for index, rgb in enumerate(EXPECTED):
        x, y = 180 + (index % 2) * 360, 180 + (index // 2) * 360
        pos = offset + 4 * (width * y + x)
        got = tuple(raw[pos:pos + 3])
        if max(abs(x - y) for x, y in zip(got, rgb)) > 2:
            raise ValueError(f'Quadrant {index} expected {rgb}, got {got}')


def run(serial, apk):
    def adb(*args):
        return subprocess.check_output(['adb', '-s', serial, *args], timeout=60)

    if adb('shell', 'getprop', 'ro.product.model').strip() != b'RG Rotate':
        raise ValueError('Wrong device')
    def focused():
        return any(b'mCurrentFocus=' in row and PACKAGE.encode() in row
                   for row in adb('shell', 'dumpsys', 'window').splitlines())

    adb('install', '--no-incremental', '-r', apk)
    adb('shell', 'am', 'force-stop', PACKAGE)
    try:
        for phase in ('launch', 'resume'):
            adb('shell', 'am', 'start', '-W', '-n', PACKAGE + '/.Check')
            time.sleep(2)
            if not focused():
                raise RuntimeError('Diagnostic is not foreground. Check the display and lock screen.')
            check(adb('exec-out', 'screencap'))
            print(f'{phase} passed, 720x720, all four colors')
            if phase == 'launch':
                adb('shell', 'input', 'keyevent', 'KEYCODE_HOME')
                time.sleep(2)
    finally:
        adb('shell', 'am', 'force-stop', PACKAGE)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('serial')
    args = parser.parse_args()
    run(args.serial, Path(os.getenv('OUTRUN_ROOT', '/Volumes/OutRunBuild')) / 'android/probe/check.apk')

"""Read-only SurfaceFlinger and app diagnostics for one foreground Rotate race."""
import argparse
import re
import subprocess
import time
from pathlib import Path


def split_sample(response):
    latency, _, counters = response.partition('ROTATE_PAGES\n')
    if not latency.strip():
        raise RuntimeError('The OutRun layer disappeared. Partial samples were saved.')
    # The second column is actualPresentTime. Ignore zero and the sentinel
    # SurfaceFlinger uses while a buffer is still waiting to be presented.
    stamps = [int(row[1]) for line in latency.splitlines() if len(row := line.split()) == 3
              and row[1].isdigit() and 0 < int(row[1]) < 2**63 - 1]
    return latency, max(stamps, default=0), counters


def capture(serial, seconds, output):
    def shell(command):
        return subprocess.check_output(['adb', '-s', serial, 'shell', '-T', command],
                                       text=True, errors='replace', timeout=15)

    if shell('getprop ro.product.model').strip() != 'RG Rotate':
        raise ValueError('Select the RG Rotate by adb serial')
    layers = [s for s in shell('dumpsys SurfaceFlinger --list').splitlines()
              if re.fullmatch(r'SurfaceView\[outrun\.recomp/outrun\.recomp\.Game\]\(BLAST\)#\d+', s)]
    if len(layers) != 1:
        raise ValueError('Start the game first. Expected one visible OutRun SurfaceView.')
    app = "run-as outrun.recomp sh -c 'cd files/game && "
    log = shell(app + 'ls -t logs/outrun_*.log | head -1' + "'").strip()
    if not re.fullmatch(r'logs/outrun_\d+\.log', log):
        raise ValueError('No game log in private storage')
    output.mkdir(mode=0o700, parents=True, exist_ok=False)
    start = time.monotonic()
    index = 0
    with (output / 'sys.log').open('w') as system:
        while time.monotonic() - start < seconds:
            # Collect read-only, system-wide page counters in the same adb
            # request. They distinguish periods of paging from steady load.
            response = shell(f'dumpsys SurfaceFlinger --latency "{layers[0]}"; '
                             'echo ROTATE_PAGES; cat /proc/uptime; '
                             'grep -E "^(MemAvailable|SwapFree):" /proc/meminfo 2>/dev/null; '
                             'grep -E "^(pswpin |pswpout |allocstall_|pgmajfault |compact_stall )" '
                             '/proc/vmstat 2>/dev/null || true')
            data, latest, counters = split_sample(response)
            system.write(f'layer{index} latest_present_ns={latest} uptime {counters}')
            (output / f'layer{index}.tsv').write_text(data)
            if index % 6 == 0:
                system.write(shell("dumpsys battery | grep 'temperature:'; "
                                   "for c in 0 6; do d=/sys/devices/system/cpu/cpu$c/cpufreq; "
                                   "echo cpu$c max_khz=$(cat $d/scaling_max_freq 2>/dev/null) "
                                   "current_khz=$(cat $d/scaling_cur_freq 2>/dev/null); done; "
                                   "dumpsys thermalservice | sed -n '/Current temperatures from HAL/,$p' | "
                                   "grep -E 'Temperature.*(soc-|cputop-|gpu-|board-)thmzone' | head -4; "
                                   "dumpsys meminfo outrun.recomp:game | grep 'TOTAL PSS'; date"))
                system.flush()
            index += 1
            time.sleep(max(0, start + index - time.monotonic()))
    lines = shell(app + f'cat {log}' + "'")
    (output / 'race.log').write_text(lines)
    if 'ROTATE_DISPLAY' not in lines:
        raise ValueError('No display timestamps. Enable OUTRUN_ROTATE_TIMING=1 before launching the game.')
    print(f'Saved {index} layer snapshots and {log} to {output}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('serial')
    parser.add_argument('seconds', type=int)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.seconds < 1:
        parser.error('seconds must be positive')
    capture(args.serial, args.seconds, args.output)

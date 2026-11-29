#!/usr/bin/env python3
"""Reset and record the optional device replay; measure full-frame SPI completion."""
import argparse
import json
from pathlib import Path
import re
import statistics
import time

from capture_screen import choose_port, open_port


def summarize(lines):
    frames = [tuple(map(int,m.groups())) for line in lines
              if (m := re.search(r'TEA_BENCH: FRAME (\d+) (\d+) (\d+)',line))]
    if len(frames) != 720 or [f[0] for f in frames] != list(range(720)):
        raise RuntimeError(f'Expected 720 ordered frames, received {len(frames)}')
    result = {}
    for scene,begin in [('serve',0),('brew',240),('highpour',480)]:
        samples = frames[begin+20:begin+240]
        intervals = [(b[1]-a[1])/1000 for a,b in zip(samples,samples[1:])]
        if min(intervals) <= 0:
            raise RuntimeError('Missing or unordered transfer completion timestamps')
        result[scene] = {
            'measured_frames':len(samples),
            'display_fps':(len(samples)-1)*1e6/(samples[-1][1]-samples[0][1]),
            'frame_interval_median_ms':statistics.median(intervals),
            'frame_interval_p95_ms':sorted(intervals)[int(.95*(len(intervals)-1))],
            'render_mean_ms':statistics.mean(f[2] for f in samples)/1000,
        }
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port')
    parser.add_argument('--output',type=Path,required=True)
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True,exist_ok=True)
    lines = []
    with open_port(choose_port(args.port)) as port, args.output.open('w') as log:
        port.reset_input_buffer()
        port.rts = True
        time.sleep(.12)
        port.rts = False
        until = time.monotonic()+180
        while time.monotonic()<until:
            line = port.readline().decode('utf-8',errors='replace')
            if not line:
                continue
            log.write(line)
            log.flush()
            lines.append(line)
            if 'TEA_BENCH' not in line or 'FRAME ' not in line:
                print(line.rstrip(),flush=True)
            if 'TEA_BENCH: RESULT end' in line:
                break
        else:
            raise RuntimeError('Timed out waiting for device measurement')
    result = summarize(lines)
    args.output.with_suffix('.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__ == '__main__':
    main()

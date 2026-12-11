"""Pull FFT frames out of a USB capture and write them as the 514 SPI words.

The output is what the MCU receives on SPI3 (spi_frame_tx.sv), one hex word
per line, for spectro_host.c. It reads both USB capture formats from earlier
FPGA builds: fft_live.py captures and the fft_capture.py captures in
fpga/model/captures/fft_*.bin.

  python frame_from_capture.py ../../fpga/model/captures/fft_sweep.bin --index 20 > frame.hex
"""

import argparse
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / 'fpga' / 'model'))
from fft_live import parse   # noqa: E402
import fft_capture            # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument('capture')
ap.add_argument('--index', type=int, default=0, help='which frame in the capture')
ap.add_argument('--all', action='store_true', help='write every frame, one after another')
a = ap.parse_args()

data = pathlib.Path(a.capture).read_bytes()
frames, _, bad = parse(data)
if not frames:
    # fft_capture.py format: each packet holds the input and all 512 bins
    for p in fft_capture.parse(data)[0]:
        words = [0xA55A, (p['frame'] << 8) | p['shift']]
        for k in range(256):
            words += [int(p['re'][k]) & 0xFFFF, int(p['im'][k]) & 0xFFFF]
        frames.append({'frame': p['frame'], 'words': words})
if not frames:
    sys.exit(f'no frames in {a.capture} ({bad} bad checksums)')
for f in (frames if a.all else [frames[min(a.index, len(frames) - 1)]]):
    for w in f['words']:      # A55A, header, re/im of X[0..255]
        print(f'{int(w):04X}')
print(f'{len(frames)} frames, using frame {f["frame"]}', file=sys.stderr)

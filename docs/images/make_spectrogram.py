"""Draw the home page spectrogram from the hardware FFT sweep capture.

Run from docs/:  python3 images/make_spectrogram.py
Uses only the standard library. Output is 16 gray levels, like the e-paper.
"""
import math, struct, sys, zlib

sys.path.insert(0, '../fpga/model')
from fft_capture import SYNC, N, PACKET

data = open('../fpga/model/captures/fft_sweep.bin', 'rb').read()
cols, i = [], 0
while True:
    i = data.find(SYNC, i)
    if i < 0 or i + PACKET > len(data):
        break
    p = data[i:i + PACKET]
    if sum(p[4:-2]) & 0xFFFF != int.from_bytes(p[-2:], 'big'):
        i += 1
        continue
    w = struct.unpack('>%dh' % (2 * N), p[6 + 2 * N:-2])
    cols.append([20 * math.log10(math.hypot(w[2 * k], w[2 * k + 1]) + 1)
                 for k in range(N // 2)])
    i += PACKET

values = sorted(v for c in cols for v in c)
lo, hi = values[len(values) // 2], values[int(len(values) * 0.998)]
PAPER, XS = 250, 10  # paper white, pixels per FFT frame

rows = bytearray()
for k in range(N // 2 - 1, -1, -1):
    rows.append(0)  # PNG filter type
    for c in cols:
        t = min(max((c[k] - lo) / (hi - lo), 0), 1)
        gray = PAPER - round(t * 15) * PAPER // 15
        rows.extend([gray] * XS)

def chunk(tag, body):
    return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body))

head = struct.pack('>IIBBBBB', len(cols) * XS, N // 2, 8, 0, 0, 0, 0)
with open('images/spectrogram-sweep.png', 'wb') as f:
    f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', head)
            + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b''))
print(len(cols), 'frames')

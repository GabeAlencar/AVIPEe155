# Signal chain math

`avipe_chain.ipynb` works through the AVIPE signal chain as plain math, one step per cell:

mic → sum of 3 → DC removal → 512-sample frames → FFT → frame to MCU → Hamming window and magnitude

- The first code cell holds every input: the test signal, the bit widths, the averaging shift, the frame size and hop, and the FFT output bits. Change it and run all cells.
- Each step ends with a plot or a table, and checks the result against the formula for it (sum-of-3 gain, DC decay, tone amplitudes, Hamming equivalence).

## Run

```bash
cd fpga/model
uv venv .venv
uv pip install --python .venv/bin/python numpy matplotlib pandas jupyter pyserial
.venv/bin/jupyter lab avipe_chain.ipynb
```

You can also open the notebook in VS Code and pick `.venv/bin/python` as the kernel.

# Hardware data

`hw_fft.ipynb` runs the same frame math (512 points, hop 312, Hamming window) on real `pcm`
samples from the FPGA, recorded with the earlier `mic_hw_test_top` programmed (now removed; it is in
git history, commit `444db54`, with `pcm_uart.sv`). The final `fpga_top` sends frames over SPI
only: check them on a scope with `scope_spi_decode.py`, or on the MCU. `fft_live.py` /
`fft_live.ipynb` need an earlier bitstream with the USB copy (below).

- `serial_capture.py` records samples from the UPduino's USB serial port (in those builds, FPGA pin
  14 drives the FT232H RXD). Run it with Windows Python, which can open the COM port: `py serial_capture.py
  --seconds 4 --out captures/NAME.bin`. It finds the baud rate (the internal oscillator is not
  exactly 12 MHz) and writes `NAME.bin` and `NAME.json`.
- `ftdi_reset.py` puts the FT232H back in serial mode. Run it once after each programming, since
  the Radiant programmer leaves it in SPI mode. It and `reset_capture.py` use `ftd2xx.dll`, so they
  run on Windows only.
- The notebook measures the real sample rate from a capture of a known tone (`tone1k`).

# Live FFT over USB (earlier builds)

The final `fpga_top` sends each frame on SPI only. Up to commit `e46e4fd`, it also sent the same
frame over the UPduino's USB serial port at 744,186 baud (`uart_frame_tx.sv` on P14): `A55A`,
`{frame number, STAGE_SHIFT}`, re/im of each bin, then a 16-bit checksum. Commit `1464b20` removed
it. These tools need that earlier bitstream:

- `fft_live.py` plots it live: `python fft_live.py` (finds the UPduino's FTDI port; or
  `--port COM5` / `/dev/ttyUSB0`). `--seconds 4 --out captures/spi_NAME.bin` records instead.
- `fft_live.ipynb` does the same in a notebook (live plot, then record and spectrogram); it is
  also section 6 of `hw_fft_full.ipynb`.
- Needs `pyserial`, `numpy`, `matplotlib`. After programming, unplug and replug the USB cable
  (or run `ftdi_reset.py` on Windows) so the FT232H is back in serial mode.

# Checking the final design

- `fft_fixed.py` is a bit-exact model of the RTL FFT. It reads the twiddle factors from
  `../src/twiddle.tv`.
- `fft_spi_check.py spi.hex in.txt pcm.txt` checks the SPI frames that `fpga/sim/fpga_top_tb.sv`
  writes against `fft_fixed.py`, bit for bit.
- `scope_spi_decode.py` decodes the SPI pins from a scope CSV save (no decode license needed).

# Other scripts and captures

- `fft_capture.py` recorded and checked the packets from an earlier FFT test build
  (`mic_fft_test_top` with `fft_frame_uart.sv`, in git history). It wrote the `captures/fft_*.bin` files, which
  `hw_fft_full.ipynb` and `mcu/test/frame_from_capture.py` read.
- `hw_capture.py` checks logic analyzer CSVs from `mic_hw_test_top`.
- `reset_capture.py` resets the FPGA through the FT232H and records how the DC removal settles
  (`captures/reset.bin`).
- In `captures/`, `tone1k`, `sweep`, `quiet`, `twotone` and the `t*.bin` files are pcm samples from
  `serial_capture.py`, and `fft_*.bin` are FFT packets from `fft_capture.py`. Each has a `.json`
  with the recording settings.

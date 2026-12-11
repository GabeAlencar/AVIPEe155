# AVIPE

Final project for E155 (Microprocessor-based Systems) at Harvey Mudd College,
Fall 2026, by Gabe Alencar and Katie Latvakoski. The project website is at
<https://gabealencar.github.io/AVIPEe155/>.

The device listens through a microphone and draws a live spectrogram on a
6-inch e-paper display. An SPH0645 I2S microphone feeds an iCE40 UP5K FPGA
(UPduino v3.1), which removes the DC offset and runs a 512-point fixed-point
FFT every 312 samples (about 20 ms). The FPGA sends bins 0 to 255 of each FFT
to an STM32L432KC (NUCLEO-L432KC) as a 514-word SPI frame (sync word `A55A`,
mode 0, 3 MHz). The MCU converts each frame to dB and draws it on a Waveshare
6inch HD e-Paper HAT (IT8951 controller) as a 10 s sweeping spectrogram from
0 to 7.8 kHz.

## Where to find things

| Folder | Contents |
|---|---|
| `docs/` | Quarto source for the project website |
| `fpga/src/` | SystemVerilog source, top level `fpga_top.sv` |
| `fpga/sim/` | Testbenches |
| `fpga/Radiant/` | Lattice Radiant project (`AVIPEe155.rdf`) and pin constraints (`AVIPEe155.pdc`) |
| `fpga/model/` | Python models and notebooks: the bit-exact FFT model, capture and decode scripts, and recorded captures ([README](fpga/model/README.md)) |
| `mcu/src/` | MCU firmware: frame receive, spectrogram, plot, and IT8951 driver ([README](mcu/README.md)) |
| `mcu/lib/` | E155 lab libraries (GPIO, RCC, FLASH) |
| `mcu/segger/` | SEGGER Embedded Studio project |
| `mcu/test/` | PC preview of what the display draws |
| `release/` | The FPGA bitstream as programmed on the board (`AVIPEe155_fpga.bin`) |

## FPGA

`fpga_top` runs on one 12 MHz clock from the internal oscillator (HSOSC, 48 MHz
/ 4; measured 12.034 MHz). The modules, in data order:

- `i2s_receiver` (`i2s_clkgen`, `i2s_deserializer`): 3 MHz bit clock, one
  18-bit sample per 64 bit clocks (46.875 kHz)
- `sum_of_3`: adds each group of 3 samples (15.625 kHz; measured 15,669.7 Hz)
- `dc_removal`: subtracts a running average, 16-bit output
- `ring_buffer` (`dual_port_ram`): the last 512 samples, a new frame every 312
- `fft_controller` and `fft` (`fft_agu`, `fft_butterfly`, `parity_steer`,
  `memory`, `math`): 512-point FFT, `STAGE_SHIFT` = 1
- `spi_frame_tx` (`spi_word_tx`): the SPI master that sends each frame

`counter` is a shared helper. `fft_busy` on P44 (J3-15) is
high while the FFT runs, as a scope trigger.

**Program the board with the released bitstream:**

```bash
openFPGALoader -c ft232 -b ice40_generic -f release/AVIPEe155_fpga.bin
```

**Build from source:** open `fpga/Radiant/AVIPEe155/AVIPEe155.rdf` in Lattice
Radiant and run the whole flow. The bitstream is written to
`impl_1/AVIPEe155_impl_1.bin` (not tracked). `memory.sv` loads the FFT twiddle
factors from `fpga/src/twiddle.tv`.

**Simulate:** each module has a testbench in `fpga/sim`. `fpga_top_tb` uses
`hsosc_sim.sv` in place of HSOSC and writes the SPI frames for
`fpga/model/fft_spi_check.py`, which checks them against the bit-exact model.
`fft_tb.sv` gives its Verilator command in its header.

## MCU

Open `mcu/segger/avipe_display.emProject` in SEGGER Embedded Studio, build the
Debug configuration, and download it over J-Link (SWD). `printf` output goes to
the Debug Terminal over RTT. [mcu/README.md](mcu/README.md) has the wiring, the
display bring-up steps, and the PC preview.

## Wiring

- Microphone: `BCLK` to P11 (J1-4), `LRCL` to P6 (J1-5), `DOUT` to P48 (J1-7),
  `3V` to +3.3 V (J3-2), `GND` and `SEL` to ground (J3-1).
- Reset: push button SW0 (P34).
- FPGA to MCU: dev board DIP switch SW7. Turn on only PB3-P21, PB5-P10 and
  PA9-P25.
- MCU to display: see the table in [mcu/README.md](mcu/README.md#wiring). Set
  the HAT's interface switch to SPI.

When it runs, the MCU draws the plot background, then a new strip every 0.2 s.
At the end of each 10 s sweep it clears the plot and starts again.

## Website

The site source is in `docs/`. Preview it with `cd docs && quarto preview`.
Publish it with `cd docs && quarto publish gh-pages`, which builds the site
into the `gh-pages` branch. Code listings on the site are read from the source
files when the site builds (`docs/include-code.lua`).

# Display MCU (STM32L432KC)

The MCU receives the FFT frames from the FPGA on SPI3 and draws them on the Waveshare 6inch HD e-Paper HAT (IT8951 controller, 1448 x 1072 panel, drawn at 1440 x 1072) as a sweeping spectrogram: time left to right over 10 s, frequency from 0 to 7.8 kHz bottom to top, loudness as dithered black.

## Files

| File | What it does |
|---|---|
| `src/config.h` | Pins, VCOM, waveform modes, image size, sample rate, Hamming window, and the bring-up screens. Everything you may need to change. |
| `src/main.c` | Boot, then the spectrogram loop, and the safety net that resets the MCU if the display stops answering. Logs to the SEGGER debug terminal (RTT). |
| `src/fpga_link.c` | SPI3 slave receive with DMA2 channel 1, re-armed from the cs_b interrupt (EXTI9) in the gap between frames. |
| `src/frame.h` | The frame format the FPGA sends. |
| `src/spectrogram.c` | Turns each frame into one column of loudness levels (in the interrupt, with the Hamming window), keeps the last 128, and draws the strip at the scan line. |
| `src/plot.c` | Full-screen images 16 rows at a time, because the whole 193 KB (192,960-byte) image does not fit in the 64 KB SRAM: the spectrogram background (title, axes, grid) and the test screen. |
| `src/it8951.c` | IT8951 driver over SPI1, with DMA1 channel 3 for the image data. Draws the next band while DMA sends the current one. |
| `src/timing.c` | Microsecond clock from TIM2, and `delay_ms`. |
| `src/font5x7.h` | 5 x 7 font for the labels. |
| `lib/` | E155 lab libraries (GPIO, RCC, FLASH) from lab 6, with the PLL setup fixed and `pinResistor`, `pinAltFunction` and `pinSpeedHigh` added. |
| `segger/avipe_display.emProject` | SEGGER Embedded Studio project. |
| `test/` | PC preview of the spectrogram (`spectro_host.c`, `frame_from_capture.py`). |

## Build and flash

Open `segger/avipe_display.emProject` in SEGGER Embedded Studio and build the Debug configuration (Release also works). Download it with Target > Download over J-Link (SWD): the NUCLEO's ST-LINK must be reflashed as a J-Link, or use an external J-Link. `printf` goes to the Debug Terminal over RTT. Every 5 s the firmware prints the good and bad frame counts (`fpga_link_good`, `fpga_link_bad`).

## Wiring

Every MCU pin here is on the E155 breadboard adapter (J1 and J3 are the adapter's two 20-pin headers). PA1 and PA4 are not on the adapter, so the display clock is on PA5 and the FPGA cs_b is on PA9. Leave adapter J3-9 (PB7) unconnected: the Nucleo ties it to PA5.

| Signal | MCU pin | Adapter pin | Other end | HAT 40-pin header |
|---|---|---|---|---|
| e-paper SCLK | PA5, SPI1_SCK | J1-17 | HAT SCLK | 23 |
| e-paper MOSI | PA12, SPI1_MOSI | J3-10 | HAT MOSI | 19 |
| e-paper MISO | PA11, SPI1_MISO | J3-6 | HAT MISO | 21 |
| e-paper CS | PA8 | J1-14 | HAT CS | 24 |
| e-paper HRDY | PB0 (pull-down) | J1-11 | HAT HRDY | 18 |
| e-paper RST | PB1 | J3-8 | HAT RST | 11 |
| e-paper 5V | +5V | J1-19 | HAT 5V | 2 |
| e-paper GND | GND | J1-18 | HAT GND | 6 |

The FPGA link needs no wires: fpga_top drives sck, mosi and cs_b on P21, P10 and P25, which dev board DIP switch SW7 connects to PB3, PB5 and PA9. Turn on only those three SW7 switches (PB3-P21, PB5-P10, PA9-P25) and leave the rest off, since PA5 and PA11 are the display's SPI. Jumpers through the ribbon cable and back made sck ring and double-count bits. PB4, between PB3 and PB5 on the ribbon, is driven low as a shield.

Set the HAT's interface switch to SPI. The FPGA's `fft_busy` pin is not needed.

## What it shows

A sweeping spectrogram (`spectrogram.c`). Time runs left to right over `SWEEP_SECONDS` (10 s), frequency bottom to top, loudness as dithered black. Frames are received in the background (cs_b interrupt + DMA), and every `SG_STEP_US` (0.2 s) only the strip at the scan line is redrawn with the fast A2 waveform. The plot has a frequency axis in kHz and a time axis in seconds. After each pass the plot area (not the axes) gets a GC16 clear.

For bring-up, `TEST_SCREEN_ONLY` shows a test screen instead.

## Display bring-up

1. `EPD_VCOM_MV` in `config.h` is 0, which leaves VCOM as the controller reports it (printed at boot). To override it, set it to the value on the display's flat cable without the minus sign (1530 for `-1.53V`).
2. Set `TEST_SCREEN_ONLY` to 1, build, and run. The debug terminal should print the panel size (1448 x 1072) and the firmware and LUT versions. If it times out, check the 5 V supply, the SPI switch, and HRDY (PB0 has a pull-down, so an unplugged HAT always times out).
3. The screen should match the test pattern: a border, a diagonal from the top left to the bottom right, "TOP LEFT" and "BOTTOM RIGHT" in those corners, and a ruler with a mark every 8 pixels.
   - Text broken up in 8-pixel groups means the bit order is wrong: flip `EPD_LSB_FIRST`.
4. Set `TEST_SCREEN_ONLY` back to 0 and connect the FPGA.

Fast updates use A2 (`EPD_MODE_FAST`), a black and white waveform. The spectrogram draws each strip with A2 and clears the plot area with GC16 after each sweep, to remove the ghosting A2 leaves. The log prints how long the updates take.

## How the frame is received

The FPGA is the SPI master (`spi_frame_tx.sv`). Every 20 ms it sends 514 16-bit words in mode 0 at 3 MHz, with cs_b low for the whole frame (2.858 ms measured; 514 words of 65 clocks at 12 MHz is 2.78 ms):

```
A55A | {frame number, STAGE_SHIFT} | re X[0], im X[0], ..., re X[255], im X[255]
```

cs_b rising on PA9 at the end of a frame raises EXTI9. The interrupt hands the finished frame to `spectrogram_push`, then resets SPI3, starts DMA for 514 words, and enables SPI3 in the gap before the next frame, so every word stays aligned and every frame is received while the main loop draws. A frame whose first word is not `A55A` is dropped. `spectrogram.c` keeps the last `SG_RING` (128) frames.

## Preview on a PC

`spectro_host.c` runs `spectrogram.c` and `plot.c` on a PC and writes the image the display would show, from every frame in a capture. From `mcu/test`, in WSL or Linux (needs Python with numpy):

```bash
gcc -O2 -I../src spectro_host.c ../src/spectrogram.c ../src/plot.c -lm -o spectro_host
python frame_from_capture.py ../../fpga/model/captures/fft_sweep.bin --all | ./spectro_host > spectro.pgm
```

The final bitstream sends frames over SPI only, so the captures come from earlier builds that also sent each FFT over the UPduino's USB serial port. `frame_from_capture.py` reads both of their formats: the `fft_*.bin` files in `fpga/model/captures` and `fft_live.py` recordings. `spectro_host` also reads the `spi.hex` that `fpga/sim/fpga_top_tb.sv` writes (`./spectro_host < spi.hex`).

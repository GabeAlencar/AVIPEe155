// config.h
// Gabe Alencar gmenendezdealencar@g.hmc.edu
// 11/19/26
//
// Pins, image size and display settings for the AVIPE display MCU.
// Every setting that may need a change during bring-up is here.

#ifndef CONFIG_H
#define CONFIG_H

// No includes, so the host preview (mcu/test) can use it too. The pin names
// (PA4, ...) come from STM32L432KC_GPIO.h in the files that use them.

// ---- FPGA link: SPI3 slave, FPGA is the master (spi_frame_tx.sv) ----
// mode 0, 16-bit words, MSB first, 3 MHz sck, cs_b low for the whole frame.
// The FPGA pins reach the MCU through dev board DIP switch SW7 (see README).
#define FPGA_SCK    PB3     // SPI3_SCK  AF6  <- FPGA P21 through SW7
#define FPGA_MOSI   PB5     // SPI3_MOSI AF6  <- FPGA P10 through SW7
#define FPGA_SPI_AF 6       // alternate function number of SPI3 on PB3 and PB5
#define FPGA_CS     PA9     // GPIO input     <- FPGA P25 through SW7, cs_b (EXTI9)

// ---- IT8951 e-paper controller: SPI1 master ----
#define EPD_SCK     PA5     // SPI1_SCK  AF5  -> HAT SCLK, adapter J1-17
#define EPD_MISO    PA11    // SPI1_MISO AF5  <- HAT MISO, adapter J3-6
#define EPD_MOSI    PA12    // SPI1_MOSI AF5  -> HAT MOSI, adapter J3-10
#define EPD_SPI_AF  5       // alternate function number of SPI1 on PA5, PA11 and PA12
#define EPD_CS      PA8     // GPIO output    -> HAT CS, adapter J1-14
#define EPD_HRDY    PB0     // GPIO input     <- HAT HRDY (high = ready), adapter J1-11
#define EPD_RST     PB1     // GPIO output    -> HAT RST (active low), adapter J3-8

// SPI1 clock = 80 MHz / 2^(EPD_SPI_BR+1). 3 gives 5 MHz.
#define EPD_SPI_BR  3

// VCOM in mV, without the minus sign. It is printed on the display's flat
// cable (for example "VCOM = -1.53V" means 1530). 0 leaves the controller's
// VCOM as it is; the boot log prints that value.
#define EPD_VCOM_MV 0

// IT8951 waveform modes (the same numbers for every panel: 0 INIT, 1 DU, 2 GC16;
// the A2 number depends on the LUT). EPD_MODE_FAST, the fast black/white
// update, is A2. Full screens use GC16. The spectrum plot also uses GC16 every
// EPD_FULL_EVERY updates to clear the ghosting that A2 leaves behind.
#define EPD_MODE_INIT  0
#define EPD_MODE_DU    1
#define EPD_MODE_GC16  2
#define EPD_MODE_A2    6       // A2 on the M841 LUT this panel reports
#define EPD_MODE_FAST  EPD_MODE_A2
#define EPD_FULL_EVERY 30

// 1-bpp packing. If the test screen shows text broken up in 8-pixel groups,
// flip EPD_LSB_FIRST. If it shows pairs of 8-pixel groups swapped, flip
// EPD_SWAP_BYTES.
#define EPD_LSB_FIRST  1
#define EPD_SWAP_BYTES 0

// ---- image ----
// 1 turns the image upside down, for the way the panel is mounted.
#define ROTATE_180  1

// The panel is 1448 x 1072. In 1-bpp mode the width must be a multiple of 32.
#define IMG_W       1440
#define IMG_H       1072
#define ROW_BYTES   (IMG_W / 8)
#define BAND_ROWS   16      // rows drawn and sent at a time; IMG_H must divide evenly

// ---- spectrum ----
#define FS_HZ       15669.7f    // measured sample rate (same as fft_live.py)
#define FFT_N       512
#define BINS        256
#define USE_HAMMING 0           // 1 applies the Hamming window to the bins

// 1 draws a sweeping spectrogram (spectrogram.h); 0 draws the spectrum plot.
#define SPECTROGRAM 1

// Set to 1 to show the picture in image_data.h at boot and stop. Make that
// file with mcu/test/make_image.py.
#define SHOW_IMAGE 0

// Set to 1 to draw a test screen at boot and stop (display bring-up).
#define TEST_SCREEN_ONLY 0

#endif

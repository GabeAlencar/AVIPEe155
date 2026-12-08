// main.c
// Gabe Alencar gmenendezdealencar@g.hmc.edu
// 11/19/26
//
// AVIPE display MCU: receives FFT frames from the FPGA on SPI3 and draws
// them on the 6-inch e-paper display as a sweeping spectrogram. Frames are
// received in the background (cs_b interrupt + DMA), and the main loop draws
// the strip at the scan line every SG_STEP_US. The bring-up screens in
// config.h (SHOW_IMAGE, TEST_SCREEN_ONLY) draw one screen at boot and stop.
//
// printf goes to the SEGGER Embedded Studio debug terminal (RTT).

#include <stdio.h>
#include "STM32L432KC.h"
#include "config.h"
#include "fpga_link.h"
#include "it8951.h"
#include "plot.h"
#include "spectrogram.h"
#include "timing.h"

// Safety net: if the e-paper controller stops answering (a draw timed out),
// reset the MCU. Boot pulses the controller's RST and redraws the screen, the
// same as pressing reset by hand.
static void restart(const char *why) {
    printf("IT8951 timed out (%s), restarting\n", why);
    NVIC_SystemReset();
}

// Sweeping spectrogram: frames arrive in the background, and each pass of the
// loop draws the strip for the frames that came in since the last one.
static void run_spectrogram(void) {
    if (!it8951_draw(plot_render_spectro_bg_band, EPD_MODE_GC16)) restart("background");
    fpga_link_start_async(spectrogram_push);

    uint32_t drawn = 0, strips = 0, t_log = micros();
    uint32_t t_next = micros();
    unsigned busy_ms = 0;
    spectrogram_start_sweep(0);
    while (1) {
        // one step per SG_STEP_US, so every step moves the scan line the same distance
        while ((int32_t)(micros() - t_next) < 0);
        t_next += SG_STEP_US;
        if ((int32_t)(micros() - t_next) > 0) t_next = micros() + SG_STEP_US;   // fell behind

        uint32_t newest = spectrogram_count();
        if (newest - drawn > SG_RING - 8) drawn = newest - (SG_RING - 8);
        if (newest == drawn) continue;

        // the strip at the scan line
        int x, y, w, h;
        uint32_t t = micros();
        drawn = spectrogram_plan_strip(drawn, newest, &x, &y, &w, &h);
        if (!it8951_draw_area_flags(x, y, w, h, spectrogram_strip_band, EPD_MODE_FAST, IT8951_NO_WAIT_AFTER))
            restart("strip");
        if (spectrogram_sweep_done(drawn)) {
            // end of a pass: clear only the plot area (the axes and labels
            // never change), then start the next sweep at 0 s with the frames
            // that arrive after the clear. A smaller GC16 area draws less
            // current; a supply sag during the clear froze the panel on
            // hardware. Boot still clears the whole screen.
            spectrogram_plan_clear(&x, &y, &w, &h);
            if (!it8951_draw_area(x, y, w, h, spectrogram_strip_band, EPD_MODE_GC16)) restart("sweep clear");
            drawn = spectrogram_count();
            spectrogram_start_sweep(drawn);
            t_next = micros() + SG_STEP_US;
        }
        busy_ms += (micros() - t) / 1000;
        strips++;
        if (micros() - t_log > 5000000) {
            t_log = micros();
            printf("%u frames ok, %u bad, %u strips, %u ms per strip\n", (unsigned)fpga_link_good,
                   (unsigned)fpga_link_bad, (unsigned)strips, strips ? busy_ms / (unsigned)strips : 0u);
            strips = 0;
            busy_ms = 0;
        }
    }
}

int main(void) {
    configureFlash();
    configureClock();       // 80 MHz
    timing_init();

    it8951_info_t info;
    printf("AVIPE display boot\n");
    if (!it8951_init(&info)) {
        printf("IT8951 timed out: check power, wiring, the SPI switch, and HRDY\n");
        delay_ms(1000);
        NVIC_SystemReset();     // try again rather than stay stuck
    }
    // the default SEGGER printf has no long or width support, so keep to plain %u %x %s
    printf("IT8951 %u x %u, buffer 0x%x, VCOM -%u mV\n", (unsigned)info.width, (unsigned)info.height,
           (unsigned)info.img_buf_addr, (unsigned)info.vcom_mv);
    printf("FW %s, LUT %s\n", info.fw_version, info.lut_version);

#if SHOW_IMAGE
    if (!it8951_draw(plot_render_image_band, EPD_MODE_GC16)) restart("image");
    printf("image drawn\n");
    while (1);
#elif TEST_SCREEN_ONLY
    uint32_t t = micros();
    if (!it8951_draw(plot_render_test_band, EPD_MODE_GC16)) restart("test screen");
    printf("test screen drawn in %u ms\n", (unsigned)((micros() - t) / 1000));
    while (1);
#else
    fpga_link_init();
    run_spectrogram();
#endif
}

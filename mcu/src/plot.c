// plot.c
// Gabe Alencar gmenendezdealencar@g.hmc.edu
// 11/19/26
//
// Full-screen images drawn one band of rows at a time (see plot.h).

#include <stdio.h>
#include <string.h>
#include "plot.h"
#include "font5x7.h"

#define TEXT_LEN 24

// ---- band being drawn ----
// band_y0 .. band_y1-1 are the rows in drawing coordinates; with ROTATE_180
// they are the panel rows dev_y0 .. dev_y0+rows-1 turned upside down.
static uint8_t *band;
static int      band_y0, band_y1;
static int      dev_y0;

static inline void set_px(int x, int y) {
    if (y < band_y0 || y >= band_y1 || x < 0 || x >= IMG_W) return;
#if ROTATE_180
    x = IMG_W - 1 - x;
    y = IMG_H - 1 - y;
#endif
#if EPD_LSB_FIRST
    band[(y - dev_y0) * ROW_BYTES + (x >> 3)] |= (uint8_t)(1u << (x & 7));
#else
    band[(y - dev_y0) * ROW_BYTES + (x >> 3)] |= (uint8_t)(0x80u >> (x & 7));
#endif
}

static void fill_rect(int x, int y, int w, int h) {
    int ya = y < band_y0 ? band_y0 : y;
    int yb = y + h > band_y1 ? band_y1 : y + h;
    for (int yy = ya; yy < yb; yy++)
        for (int xx = x; xx < x + w; xx++)
            set_px(xx, yy);
}

static void begin_band(uint8_t *buf, int y0, int rows) {
    band = buf;
    dev_y0 = y0;
#if ROTATE_180
    band_y0 = IMG_H - y0 - rows;
#else
    band_y0 = y0;
#endif
    band_y1 = band_y0 + rows;
    memset(buf, 0, (size_t)rows * ROW_BYTES);
}

static void end_band(int rows) {
#if EPD_SWAP_BYTES
    for (int i = 0; i < rows * ROW_BYTES; i += 2) {
        uint8_t t = band[i];
        band[i] = band[i + 1];
        band[i + 1] = t;
    }
#else
    (void)rows;
#endif
}

// ---- text ----
static int text_width(const char *s, int scale) {
    int n = (int)strlen(s);
    return n ? n * 6 * scale - scale : 0;
}

static void draw_text(int x, int y, int scale, const char *s) {
    if (y + 7 * scale <= band_y0 || y >= band_y1) return;   // not in this band
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *g = font_glyph(*s);
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 7; r++)
                if (g[c] & (1 << r))
                    fill_rect(x + c * scale, y + r * scale, scale, scale);
    }
}

void plot_render_test_band(uint8_t *buf, int y0, int rows) {
    begin_band(buf, y0, rows);

    fill_rect(0, 0, IMG_W, 6);                  // border
    fill_rect(0, IMG_H - 6, IMG_W, 6);
    fill_rect(0, 0, 6, IMG_H);
    fill_rect(IMG_W - 6, 0, 6, IMG_H);

    for (int y = band_y0; y < band_y1; y++) {   // diagonal, top left to bottom right
        int x = (int)((long)y * IMG_W / IMG_H);
        fill_rect(x - 2, y, 5, 1);
    }

    draw_text(40, 40, 8, "TOP LEFT");
    draw_text(40, 140, 4, "AVIPE DISPLAY TEST 0123456789");
    draw_text(IMG_W - 40 - text_width("BOTTOM RIGHT", 8), IMG_H - 40 - 56, 8, "BOTTOM RIGHT");

    // 1-pixel ruler: a mark every 8 pixels, longer every 64. The marks are
    // evenly spaced only if the bit order is right.
    for (int x = 0; x < IMG_W; x += 8)
        fill_rect(x, 400, 1, (x % 64) ? 30 : 60);

    end_band(rows);
}

#if SHOW_IMAGE
#include "image_data.h"     // made by mcu/test/make_image.py (gitignored)

// The picture from image_data.h, centered.
void plot_render_image_band(uint8_t *buf, int y0, int rows) {
    begin_band(buf, y0, rows);
    const int ox = (IMG_W - IMAGE_W) / 2, oy = (IMG_H - IMAGE_H) / 2;
    const int rb = (IMAGE_W + 7) / 8;
    for (int y = band_y0; y < band_y1; y++) {
        int iy = y - oy;
        if (iy < 0 || iy >= IMAGE_H) continue;
        for (int ix = 0; ix < IMAGE_W; ix++)
            if (image_bits[iy * rb + (ix >> 3)] & (0x80 >> (ix & 7))) set_px(ox + ix, y);
    }
    end_band(rows);
}
#endif

// ---- spectrogram frame: title, axes and labels ----
#include "spectrogram.h"

#define SG_FRAME_T 6
#define SG_TICK    12           // tick length outside the border
#define SG_LABEL   6            // scale of the tick labels
#define SG_AXIS    5            // scale of the axis titles

// y of frequency f (Hz) on the spectrogram, 0 Hz at the bottom
static int sg_hz_to_y(float f) {
    return SG_Y1 - 1 - (int)(f / (FS_HZ / 2.0f) * SG_H + 0.5f);
}

// Text turned 90 degrees to read bottom to top, for the y-axis title.
// (x, y) is the bottom left corner of the turned text.
static void draw_text_up(int x, int y, int scale, const char *s) {
    for (; *s; s++, y -= 6 * scale) {
        const uint8_t *g = font_glyph(*s);
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 7; r++)
                if (g[c] & (1 << r))
                    fill_rect(x + r * scale, y - (c + 1) * scale, scale, scale);
    }
}

void plot_render_spectro_bg_band(uint8_t *buf, int y0, int rows) {
    char s[TEXT_LEN];
    begin_band(buf, y0, rows);

    // border
    fill_rect(SG_X0 - SG_FRAME_T, SG_Y0 - SG_FRAME_T, SG_W + 2 * SG_FRAME_T, SG_FRAME_T);
    fill_rect(SG_X0 - SG_FRAME_T, SG_Y1, SG_W + 2 * SG_FRAME_T, SG_FRAME_T);
    fill_rect(SG_X0 - SG_FRAME_T, SG_Y0, SG_FRAME_T, SG_H);
    fill_rect(SG_X1, SG_Y0, SG_FRAME_T, SG_H);

    // y axis (frequency): a tick and label every 1 kHz, and the axis title
    // turned to read bottom to top, centered on the plot
    const int label_r = SG_X0 - SG_FRAME_T - SG_TICK - 14;    // right edge of the labels
    for (int khz = 0; khz * 1000 <= FS_HZ / 2; khz++) {
        int y = sg_hz_to_y(khz * 1000.0f);
        fill_rect(SG_X0 - SG_FRAME_T - SG_TICK, y - 1, SG_TICK, 3);
        snprintf(s, sizeof s, "%d", khz);
        draw_text(label_r - text_width(s, SG_LABEL), y - 7 * SG_LABEL / 2, SG_LABEL, s);
    }
    const char *ytitle = "FREQUENCY (KHZ)";
    int ytitle_x = label_r - text_width("0", SG_LABEL) - 30 - 7 * SG_AXIS;
    draw_text_up(ytitle_x, (SG_Y0 + SG_Y1) / 2 + text_width(ytitle, SG_AXIS) / 2, SG_AXIS, ytitle);

    // x axis (time): one sweep is SWEEP_SECONDS
    for (int t = 0; t <= SWEEP_SECONDS; t++) {
        int x = SG_X0 + t * SG_W / SWEEP_SECONDS;
        if (x >= SG_X1) x = SG_X1 - 1;
        fill_rect(x - 1, SG_Y1 + SG_FRAME_T, 3, SG_TICK);
        snprintf(s, sizeof s, "%d", t);
        draw_text(x - text_width(s, SG_LABEL) / 2, SG_Y1 + 24, SG_LABEL, s);
    }
    const char *xtitle = "TIME (S)";
    draw_text((SG_X0 + SG_X1) / 2 - text_width(xtitle, SG_AXIS) / 2, SG_Y1 + 84, SG_AXIS, xtitle);

    // dashed kHz lines inside the plot, the same rows spectrogram.c draws them on
    for (int y = band_y0; y < band_y1; y++) {
        if (y < SG_Y0 || y >= SG_Y1) continue;
        int grid = 0;
        for (int d = 0; d <= 1 && !grid; d++) {
            int fb = SG_Y1 - 1 - y - d;
            if (fb <= 0) break;
            int b = 1 + fb * (BINS - 1) / SG_H, bp = 1 + (fb - 1) * (BINS - 1) / SG_H;
            grid = (int)(b * FS_HZ / FFT_N) / 1000 != (int)(bp * FS_HZ / FFT_N) / 1000;
        }
        if (grid)
            for (int x = SG_X0; x < SG_X1; x++)
                if (x % 12 < 4) set_px(x, y);
    }

    // title, centered over the plot
    const char *title = "AVIPE E155 SPECTROGRAM";
    draw_text((SG_X0 + SG_X1) / 2 - text_width(title, 8) / 2, SG_Y0 - SG_FRAME_T - 30 - 7 * 8, 8, title);

    end_band(rows);
}

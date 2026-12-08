// frame.h
// Gabe Alencar gmenendezdealencar@g.hmc.edu
// 12/8/26
//
// The FFT frame the FPGA sends every 20 ms (spi_frame_tx.sv): 514 16-bit words,
//   A55A | {frame number, STAGE_SHIFT} | re X[0], im X[0], ..., re X[255], im X[255]

#ifndef FRAME_H
#define FRAME_H

#include "config.h"

#define FRAME_WORDS (2 + 2 * BINS)
#define FRAME_SYNC  0xA55A

#endif

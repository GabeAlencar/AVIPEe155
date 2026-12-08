// fpga_link.h
// Gabe Alencar gmenendezdealencar@g.hmc.edu
// 11/19/26
//
// Receives FFT frames from the FPGA on SPI3 (slave) with DMA2 channel 1.

#ifndef FPGA_LINK_H
#define FPGA_LINK_H

#include <stdint.h>
#include "frame.h"

void fpga_link_init(void);

// Receive every frame in the background. cb runs in the cs_b interrupt for
// each frame that starts with FRAME_SYNC; keep it short (well under 15 ms).
typedef void (*frame_callback)(const uint16_t *words);
void fpga_link_start_async(frame_callback cb);
extern volatile uint32_t fpga_link_good, fpga_link_bad;

#endif

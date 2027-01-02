/*
ESP32-QL, the RP2350 port: the picture on the DVI (mini HDMI) port, core 1.

libdvi (PicoDVI's, PIO + DMA) sends 640x480 at 60 Hz (clk_sys 252 MHz: the
bit clock; 57 Hz at 240 MHz with the keyboard on PIO-USB); this core encodes
its lines. The framebuffer is the ESP32's
(512x256, a byte a pixel: R2 G2 B2 and the VGA's sync bits, in the DMA's byte
order), each line centred (64 black pixels each side) and its 256 lines
stretched to 480.

The TMDS encoding is the RP2350's own encoder (in the SIO): a word of 4
pixels written, two pixels' symbols read a lane at a time, about 2000 cycles
a line of the 8000 there are. (A table of balanced symbols, the first
version, took most of them and the lines came late: a red screen.) Each
2-bit colour channel goes to the encoder's 2 MSBs, so its brightest is 0xc0.
The borders are a balanced black symbol (0x10's), which leaves the encoders'
DC balance as it is.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/sync.h"
#include "hardware/irq.h"
#include "hardware/structs/sio.h"

extern "C" {
#include "dvi.h"
#include "dvi_serialiser.h"
#include "dvi_timing.h"
}

#include "Video.h"

#define DVI_W      640
#define DVI_H      480
#define WORDS      (DVI_W / 2)              // TMDS words a lane (2 symbols each)
#define BORDER     ((DVI_W - QL_W) / 2)     // 64 pixels

static struct dvi_inst dvi0;

// a balanced TMDS symbol for 0x10 (nearly black), twice
static const uint32_t black_pair = 0x1f0 | 0x1f0 << 10;

// the SIO's TMDS encoder: 8 bits a pixel (R bits 1:0, G 3:2, B 5:4), each
// channel rotated to the encoder's MSBs, 2 bits of it used; the balance
// cleared (once a line)
static const uint32_t tmds_ctrl =
    SIO_TMDS_CTRL_CLEAR_BALANCE_BITS |
    (SIO_TMDS_CTRL_PIX_SHIFT_VALUE_8 << SIO_TMDS_CTRL_PIX_SHIFT_LSB) |
    (1u << SIO_TMDS_CTRL_L2_NBITS_LSB) | (1u << SIO_TMDS_CTRL_L1_NBITS_LSB) | (1u << SIO_TMDS_CTRL_L0_NBITS_LSB) |
    (10u << SIO_TMDS_CTRL_L2_ROT_LSB) |         // red: bit 1 -> 7
    (12u << SIO_TMDS_CTRL_L1_ROT_LSB) |         // green: bit 3 -> 7
    (14u << SIO_TMDS_CTRL_L0_ROT_LSB);          // blue: bit 5 -> 7

// one output line from framebuffer row (NULL: black)
static void __not_in_flash_func(encode_line)(uint32_t *tmds, const uint8_t *row)
{
    uint32_t *l0 = tmds, *l1 = tmds + WORDS, *l2 = tmds + 2 * WORDS;
    for (int i = 0; i < BORDER / 2; i++) { *l0++ = black_pair; *l1++ = black_pair; *l2++ = black_pair; }
    if (row) {
        sio_hw->tmds_ctrl = tmds_ctrl;
        // 4 pixels a word, bytes 2, 3, 0, 1 (the ESP32's DMA order): rotated
        // by 16, pixel x in the LSBs; each POP of lane 2 moves 2 pixels on
        const uint32_t *w = (const uint32_t *)row;
        for (int i = 0; i < QL_W / 4; i++) {
            const uint32_t v = w[i];
            sio_hw->tmds_wdata = (v >> 16) | (v << 16);
            *l0++ = sio_hw->tmds_peek_double_l0;
            *l1++ = sio_hw->tmds_peek_double_l1;
            *l2++ = sio_hw->tmds_pop_double_l2;
            *l0++ = sio_hw->tmds_peek_double_l0;
            *l1++ = sio_hw->tmds_peek_double_l1;
            *l2++ = sio_hw->tmds_pop_double_l2;
        }
    } else {
        for (int i = 0; i < QL_W / 2; i++) { *l0++ = black_pair; *l1++ = black_pair; *l2++ = black_pair; }
    }
    for (int i = 0; i < BORDER / 2; i++) { *l0++ = black_pair; *l1++ = black_pair; *l2++ = black_pair; }
}

static void __not_in_flash_func(core1_main)()
{
    dvi_register_irqs_this_core(&dvi0, DMA_IRQ_0);
    dvi_start(&dvi0);

    for (;;) {
        for (int y = 0; y < DVI_H; y++) {
            uint32_t *buf;
            queue_remove_blocking_u32(&dvi0.q_tmds_free, &buf);
            uint8_t **fb = VIDEO::vga.frameBuffer;
            encode_line(buf, fb ? fb[y * QL_H / DVI_H] : NULL);
            queue_add_blocking_u32(&dvi0.q_tmds_valid, &buf);
        }
    }
}

// (core 0, at start-up: clk_sys is already 240 MHz)
extern "C" void rp_dvi_start(void)
{
    dvi0.timing = &QL_DVI_TIMING;
    dvi0.ser_cfg.pio = pio0;
    dvi0.ser_cfg.sm_tmds[0] = 0;
    dvi0.ser_cfg.sm_tmds[1] = 1;
    dvi0.ser_cfg.sm_tmds[2] = 2;
    dvi0.ser_cfg.pins_tmds[0] = QL_DVI_PIN_D0;
    dvi0.ser_cfg.pins_tmds[1] = QL_DVI_PIN_D1;
    dvi0.ser_cfg.pins_tmds[2] = QL_DVI_PIN_D2;
    dvi0.ser_cfg.pins_clk = QL_DVI_PIN_CLK;
    dvi0.ser_cfg.invert_diffpairs = false;
    dvi0.scanline_callback = NULL;
    pio_set_gpio_base(pio0, 16);            // (the TMDS pins: GPIO 32-39)
    dvi_init(&dvi0, next_striped_spin_lock_num(), next_striped_spin_lock_num());
    multicore_launch_core1(core1_main);
}

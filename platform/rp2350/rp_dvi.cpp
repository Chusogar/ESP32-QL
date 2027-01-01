/*
ESP32-QL, the RP2350 port: the picture on the DVI (mini HDMI) port, core 1.

libdvi (PicoDVI's, PIO + DMA) sends 640x480 at 57 Hz (clk_sys 240 MHz: the
bit clock); this core encodes its lines. The framebuffer is the ESP32's
(512x256, a byte a pixel: R2 G2 B2 and the VGA's sync bits, in the DMA's byte
order), each line centred (64 black pixels each side) and its 256 lines
stretched to 480.

The TMDS encoding is a lookup: each colour channel has 4 levels (2 bits), and
for each a TMDS symbol with as many ones as zeros exists (0x10, 0x55, 0xaa,
0xef: symbols 0x1f0, 0x133, 0x233, 0x2f0). Balanced symbols leave the link's
DC balance where it is, so a pixel's symbols never depend on the ones before
and a line is two table lookups a pixel and lane.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/sync.h"
#include "hardware/irq.h"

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

// each lane's symbol for each framebuffer byte (lane 0 blue, 1 green, 2 red)
static uint32_t sym[3][256];
static uint32_t black_pair;

static void build_tables()
{
    static const uint32_t level[4] = {0x1f0, 0x133, 0x233, 0x2f0};
    for (int p = 0; p < 256; p++) {
        sym[2][p] = level[p & 3];               // R: bits 0-1
        sym[1][p] = level[(p >> 2) & 3];        // G: bits 2-3
        sym[0][p] = level[(p >> 4) & 3];        // B: bits 4-5
    }
    black_pair = level[0] | level[0] << 10;
}

// one output line from framebuffer row src (NULL: black)
static void __not_in_flash_func(encode_line)(uint32_t *tmds, const uint8_t *row)
{
    for (int lane = 0; lane < 3; lane++) {
        uint32_t *d = tmds + lane * WORDS;
        const uint32_t *s = sym[lane];
        for (int i = 0; i < BORDER / 2; i++) *d++ = black_pair;
        if (row) {
            // 4 pixels a word, bytes 2, 3, 0, 1 (the ESP32's DMA order)
            const uint32_t *w = (const uint32_t *)row;
            for (int i = 0; i < QL_W / 4; i++) {
                const uint32_t v = w[i];
                d[0] = s[(v >> 16) & 0xff] | s[v >> 24] << 10;
                d[1] = s[v & 0xff] | s[(v >> 8) & 0xff] << 10;
                d += 2;
            }
        } else {
            for (int i = 0; i < QL_W / 2; i++) *d++ = black_pair;
        }
        for (int i = 0; i < BORDER / 2; i++) *d++ = black_pair;
    }
}

// (a copy in RAM: core 1 must not wait on the flash, which core 0's 68008 keeps busy)
static inline void __attribute__((always_inline)) copy_words(uint32_t *d, const uint32_t *s, int n)
{
    while (n--) *d++ = *s++;
}

static void __not_in_flash_func(core1_main)()
{
    dvi_register_irqs_this_core(&dvi0, DMA_IRQ_0);
    dvi_start(&dvi0);

    static uint32_t last[3 * WORDS];        // the last line encoded (the next is often the same)
    int last_src = -1;
    for (;;) {
        for (int y = 0; y < DVI_H; y++) {
            uint32_t *buf;
            queue_remove_blocking_u32(&dvi0.q_tmds_free, &buf);
            uint8_t **fb = VIDEO::vga.frameBuffer;
            const int src = y * QL_H / DVI_H;
            if (fb && src == last_src) {
                copy_words(buf, last, 3 * WORDS);
            } else {
                encode_line(buf, fb ? fb[src] : NULL);
                if (fb) { copy_words(last, buf, 3 * WORDS); last_src = src; }
            }
            if (y == DVI_H - 1) last_src = -1;      // (the next frame from the framebuffer again)
            queue_add_blocking_u32(&dvi0.q_tmds_valid, &buf);
        }
    }
}

// (core 0, at start-up: clk_sys is already 240 MHz)
extern "C" void rp_dvi_start(void)
{
    build_tables();
    dvi0.timing = &dvi_timing_640x480p_57hz_240mhz;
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

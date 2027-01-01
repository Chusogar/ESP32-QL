/*
ESP32-QL, the RP2350 port: pwm_audio's API on a PWM pin (QL_AUDIO_PIN, an RC
filter and an amplifier after it). The samples go through a ring that a DMA
channel empties into the PWM's level at the QL's rate (a DMA timer), with no
interrupt; its fill is what the emulator's frame loop keeps near its target.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "pwm_audio.h"

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pwm.h"

#define RING_SAMPLES 2048                   // 16-bit each: 4 KB, aligned for the DMA's ring
static uint16_t ring[RING_SAMPLES] __attribute__((aligned(RING_SAMPLES * 2)));
static uint32_t wr = 0;                     // the next sample written (index)
static int dma_ch = -1;
static int8_t volume = 0;                   // -16 .. 0
static int rate = 22050;
static uint slice;

static uint32_t rd(void)
{
    if (dma_ch < 0) return wr;
    return (uint32_t)((dma_hw->ch[dma_ch].read_addr - (uintptr_t)ring) / 2) % RING_SAMPLES;
}

static uint32_t queued(void)
{
    return (wr - rd()) % RING_SAMPLES;
}

esp_err_t pwm_audio_init(const pwm_audio_config_t *cfg)
{
    (void)cfg;
    for (int i = 0; i < RING_SAMPLES; i++) ring[i] = 128;
    gpio_set_function(QL_AUDIO_PIN, GPIO_FUNC_PWM);
    slice = pwm_gpio_to_slice_num(QL_AUDIO_PIN);
    pwm_config c = pwm_get_default_config();
    pwm_config_set_wrap(&c, 255);               // 8 bits: clk_sys / 256
    pwm_init(slice, &c, true);
    pwm_set_gpio_level(QL_AUDIO_PIN, 128);
    return ESP_OK;
}

esp_err_t pwm_audio_deinit(void) { return ESP_OK; }

esp_err_t pwm_audio_set_param(int r, ledc_timer_bit_t bits, int ch)
{
    (void)bits; (void)ch;
    rate = r;
    return ESP_OK;
}

esp_err_t pwm_audio_start(void)
{
    if (dma_ch >= 0) return ESP_OK;
    dma_ch = dma_claim_unused_channel(true);
    const int timer = dma_claim_unused_timer(true);
    // the rate: clk_sys * x / y (22050 Hz from 240 MHz: 6 / 65306, 0.002 % off)
    const uint32_t sys = clock_get_hz(clk_sys);
    uint16_t best_x = 1, best_y = 0xffff;
    double best_err = 1e9;
    for (uint32_t x = 1; x <= 64; x++) {
        const double y = (double)sys * x / rate;
        if (y > 65535) break;
        const double e = y - (uint32_t)(y + 0.5) < 0 ? (uint32_t)(y + 0.5) - y : y - (uint32_t)(y + 0.5);
        if (e < best_err) { best_err = e; best_x = (uint16_t)x; best_y = (uint16_t)(y + 0.5); }
    }
    dma_timer_set_fraction(timer, best_x, best_y);

    dma_channel_config c = dma_channel_get_default_config(dma_ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_ring(&c, false, 12);     // the read address wraps at 4 KB
    channel_config_set_dreq(&c, dma_get_timer_dreq(timer));
    // (a 16-bit write to the compare register: both halves, A and B, the level)
    dma_channel_configure(dma_ch, &c, &pwm_hw->slice[slice].cc, ring,
                          dma_encode_endless_transfer_count(), true);
    return ESP_OK;
}

esp_err_t pwm_audio_stop(void) { return ESP_OK; }

esp_err_t pwm_audio_write(uint8_t *in, size_t len, size_t *written, TickType_t wait)
{
    const uint64_t until = time_us_64() + (uint64_t)wait * 1000;
    size_t n = 0;
    while (n < len) {
        if (queued() >= RING_SAMPLES - 1) {
            if (time_us_64() >= until) break;
            rp_usb_poll();
            continue;
        }
        const int s = in[n++];
        ring[wr] = (uint16_t)(128 + (s - 128) * (volume + 16) / 16);
        wr = (wr + 1) % RING_SAMPLES;
    }
    if (written) *written = n;
    return n == len ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t pwm_audio_set_volume(int8_t v)
{
    if (v < -16) v = -16;
    if (v > 0) v = 0;
    volume = v;
    return ESP_OK;
}

uint32_t pwm_audio_rbstats(void)
{
    return queued();
}

/*
ESP32-QL, the PC port: pwm_audio's API on the PC's sound (SDL2): the
samples (8-bit unsigned, mono) through a ring buffer that the sound card
empties, whose fill the emulator's frame loop keeps near its target, as on
the ESP32.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "pwm_audio.h"
#include <SDL.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

using namespace std;

static mutex m;
static condition_variable cv;
static vector<uint8_t> ring;
static size_t rd = 0, count = 0;
static int8_t volume = 0;                   // -16 .. 0
static int rate = 22050;
static SDL_AudioDeviceID dev = 0;

static void callback(void *user, Uint8 *out, int len)
{
    (void)user;
    lock_guard<mutex> l(m);
    for (int i = 0; i < len; i++) {
        if (count) {
            const int s = ring[rd];
            rd = (rd + 1) % ring.size();
            count--;
            out[i] = (Uint8)(128 + (s - 128) * (volume + 16) / 16);
        } else {
            out[i] = 128;
        }
    }
    cv.notify_all();
}

extern "C" esp_err_t pwm_audio_init(const pwm_audio_config_t *cfg)
{
    lock_guard<mutex> l(m);
    ring.assign(cfg->ringbuf_len ? cfg->ringbuf_len : 3072, 128);
    rd = count = 0;
    return ESP_OK;
}

extern "C" esp_err_t pwm_audio_deinit(void)
{
    if (dev) SDL_CloseAudioDevice(dev);
    dev = 0;
    return ESP_OK;
}

extern "C" esp_err_t pwm_audio_set_param(int r, ledc_timer_bit_t bits, int ch)
{
    (void)bits; (void)ch;
    rate = r;
    return ESP_OK;
}

extern "C" esp_err_t pwm_audio_start(void)
{
    if (dev) return ESP_OK;
    SDL_AudioSpec want = {}, have = {};
    want.freq = rate;
    want.format = AUDIO_U8;
    want.channels = 1;
    want.samples = 512;
    want.callback = callback;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!dev) {
        // no sound card: the samples still leave the ring at the QL's rate,
        // so the frame loop keeps its pace
        printf("audio: %s (silent)\n", SDL_GetError());
        thread([] {
            Uint8 buf[441];
            for (;;) { this_thread::sleep_for(chrono::milliseconds(20)); callback(NULL, buf, rate / 50); }
        }).detach();
        return ESP_OK;
    }
    SDL_PauseAudioDevice(dev, 0);
    return ESP_OK;
}

extern "C" esp_err_t pwm_audio_stop(void)
{
    if (dev) SDL_PauseAudioDevice(dev, 1);
    return ESP_OK;
}

extern "C" esp_err_t pwm_audio_write(uint8_t *in, size_t len, size_t *written, TickType_t wait)
{
    unique_lock<mutex> l(m);
    size_t n = 0;
    const auto until = chrono::steady_clock::now() + chrono::milliseconds(wait);
    while (n < len) {
        if (count == ring.size()) {
            if (cv.wait_until(l, until) == cv_status::timeout && count == ring.size()) break;
            continue;
        }
        ring[(rd + count) % ring.size()] = in[n++];
        count++;
    }
    if (written) *written = n;
    return n == len ? ESP_OK : ESP_ERR_TIMEOUT;
}

extern "C" esp_err_t pwm_audio_set_volume(int8_t v)
{
    if (v < -16) v = -16;
    if (v > 0) v = 0;
    volume = v;
    return ESP_OK;
}

extern "C" uint32_t pwm_audio_rbstats(void)
{
    lock_guard<mutex> l(m);
    return (uint32_t)count;
}

// ESP32-QL PC port: pwm_audio's API on the PC's sound (SDL, pc_audio.cpp):
// 8-bit unsigned samples into a ring buffer, the volume -16..0
#pragma once
#include "pc_esp.h"
#include "freertos/FreeRTOS.h"

typedef enum { LEDC_TIMER_8_BIT = 8, LEDC_TIMER_10_BIT = 10 } ledc_timer_bit_t;
typedef enum { LEDC_CHANNEL_0, LEDC_CHANNEL_1 } ledc_channel_t;
typedef enum { LEDC_TIMER_0, LEDC_TIMER_1 } ledc_timer_t;
typedef struct {
    int gpio_num_left, gpio_num_right;
    ledc_channel_t ledc_channel_left, ledc_channel_right;
    ledc_timer_t ledc_timer_sel;
    ledc_timer_bit_t duty_resolution;
    uint32_t ringbuf_len;
} pwm_audio_config_t;


#ifdef __cplusplus
extern "C" {
#endif
esp_err_t pwm_audio_init(const pwm_audio_config_t *cfg);
esp_err_t pwm_audio_deinit(void);
esp_err_t pwm_audio_start(void);
esp_err_t pwm_audio_stop(void);
esp_err_t pwm_audio_write(uint8_t *inbuf, size_t len, size_t *bytes_written, TickType_t ticks_to_wait);
esp_err_t pwm_audio_set_param(int rate, ledc_timer_bit_t bits, int ch);
esp_err_t pwm_audio_set_volume(int8_t volume);
uint32_t pwm_audio_rbstats(void);
#ifdef __cplusplus
}
#endif

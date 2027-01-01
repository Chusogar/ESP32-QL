// ESP32-QL PC port
#pragma once
#include "pc_esp.h"
#define CHIP_FEATURE_EMB_FLASH (1 << 0)
#define CHIP_FEATURE_EMB_PSRAM (1 << 6)
typedef enum { CHIP_ESP32 = 1 } esp_chip_model_t;
typedef struct { esp_chip_model_t model; uint32_t features; uint16_t revision; uint8_t cores; } esp_chip_info_t;
static inline void esp_chip_info(esp_chip_info_t *i) { i->model = CHIP_ESP32; i->features = 0; i->revision = 300; i->cores = 2; }

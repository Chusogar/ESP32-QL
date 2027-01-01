// ESP32-QL PC port
#pragma once
#include "pc_esp.h"
static inline esp_err_t esp_flash_get_size(void *chip, uint32_t *size) { (void)chip; *size = 4u << 20; return ESP_OK; }

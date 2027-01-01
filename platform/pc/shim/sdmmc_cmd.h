// ESP32-QL PC port: no SD card driver (the folder "sd")
#pragma once
#include "pc_esp.h"
typedef struct sdmmc_card_s { int unused; } sdmmc_card_t;

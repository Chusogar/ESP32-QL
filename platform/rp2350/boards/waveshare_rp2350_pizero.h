// ESP32-QL: the Waveshare RP2350-PiZero (RP2350B, 16 MB flash, no PSRAM
// unless one is soldered on, DVI on GPIO 32-39, PIO-USB on GPIO 28/29,
// microSD on SPI1). Pin numbers: Waveshare's schematic and demos, as used by
// other RP2350-PiZero emulators.
#ifndef _BOARDS_WAVESHARE_RP2350_PIZERO_H
#define _BOARDS_WAVESHARE_RP2350_PIZERO_H

pico_board_cmake_set(PICO_PLATFORM, rp2350)

#define WAVESHARE_RP2350_PIZERO

// the RP2350B (48 GPIOs)
#define PICO_RP2350A 0

#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1
#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif
pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (16 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif

// stdio's UART: the 40-pin header's GPIO 0 / 1
#ifndef PICO_DEFAULT_UART
#define PICO_DEFAULT_UART 0
#endif
#ifndef PICO_DEFAULT_UART_TX_PIN
#define PICO_DEFAULT_UART_TX_PIN 0
#endif
#ifndef PICO_DEFAULT_UART_RX_PIN
#define PICO_DEFAULT_UART_RX_PIN 1
#endif

// the DVI (mini HDMI): TMDS data 2/1/0 on 32/33, 34/35, 36/37, clock 38/39
#define QL_DVI_PIN_D0   36
#define QL_DVI_PIN_D1   34
#define QL_DVI_PIN_D2   32
#define QL_DVI_PIN_CLK  38

// the PIO-USB port (the keyboard with QL_USB_PIO; else the native USB-C): D+ 28, D- 29
#define QL_USB_PIN_DP   28

// the microSD (SPI1)
#define QL_SD_PIN_SCK   30
#define QL_SD_PIN_MOSI  31
#define QL_SD_PIN_MISO  40
#define QL_SD_PIN_CS    43

// the QL's sound: PWM on a header pin (an RC filter and an amplifier after it)
#ifndef QL_AUDIO_PIN
#define QL_AUDIO_PIN    20
#endif

#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

#endif

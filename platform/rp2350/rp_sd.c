/*
ESP32-QL, the RP2350 port: the microSD card over SPI, as FatFs's disk 0
(SD v1/v2, SDHC/SDXC; single- and multi-block reads and writes).

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "ff.h"
#include "diskio.h"

#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"

#define SD_SPI spi1

static DSTATUS status = STA_NOINIT;
static bool block_addr;         // SDHC/SDXC: block numbers, else bytes

static inline void cs(bool on) { gpio_put(QL_SD_PIN_CS, !on); }

static uint8_t xfer(uint8_t b)
{
    uint8_t r;
    spi_write_read_blocking(SD_SPI, &b, &r, 1);
    return r;
}

static bool wait_ready(uint32_t ms)
{
    const absolute_time_t until = make_timeout_time_ms(ms);
    do {
        if (xfer(0xff) == 0xff) return true;
    } while (!time_reached(until));
    return false;
}

static void deselect(void)
{
    cs(false);
    xfer(0xff);
}

static bool select_card(void)
{
    cs(true);
    xfer(0xff);
    if (wait_ready(500)) return true;
    deselect();
    return false;
}

// a command: its R1 (0xff: no answer)
static uint8_t cmd(uint8_t c, uint32_t arg)
{
    if (c & 0x80) {             // ACMD: CMD55 first
        c &= 0x7f;
        const uint8_t r = cmd(55, 0);
        if (r > 1) return r;
    }
    if (c != 12) {
        deselect();
        if (!select_card()) return 0xff;
    }
    uint8_t buf[6] = {(uint8_t)(0x40 | c), (uint8_t)(arg >> 24), (uint8_t)(arg >> 16), (uint8_t)(arg >> 8), (uint8_t)arg, 0x01};
    if (c == 0) buf[5] = 0x95;
    if (c == 8) buf[5] = 0x87;
    spi_write_blocking(SD_SPI, buf, 6);
    if (c == 12) xfer(0xff);
    uint8_t r;
    int n = 10;
    do r = xfer(0xff); while ((r & 0x80) && --n);
    return r;
}

static bool read_block(uint8_t *buf, unsigned n)
{
    const absolute_time_t until = make_timeout_time_ms(200);
    uint8_t t;
    do t = xfer(0xff); while (t == 0xff && !time_reached(until));
    if (t != 0xfe) return false;
    spi_read_blocking(SD_SPI, 0xff, buf, n);
    xfer(0xff);                 // the CRC
    xfer(0xff);
    return true;
}

static bool write_block(const uint8_t *buf, uint8_t token)
{
    if (!wait_ready(500)) return false;
    xfer(token);
    if (token == 0xfd) return true;     // (the multi-block write's stop)
    spi_write_blocking(SD_SPI, buf, 512);
    xfer(0xff);
    xfer(0xff);
    return (xfer(0xff) & 0x1f) == 0x05;
}

DSTATUS disk_initialize(BYTE drv)
{
    if (drv) return STA_NOINIT;

    spi_init(SD_SPI, 400 * 1000);
    gpio_set_function(QL_SD_PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(QL_SD_PIN_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(QL_SD_PIN_MISO, GPIO_FUNC_SPI);
    gpio_pull_up(QL_SD_PIN_MISO);
    gpio_init(QL_SD_PIN_CS);
    gpio_set_dir(QL_SD_PIN_CS, GPIO_OUT);
    cs(false);
    for (int i = 0; i < 10; i++) xfer(0xff);       // 80 clocks, CS high

    status = STA_NOINIT;
    block_addr = false;
    if (cmd(0, 0) == 1) {
        const absolute_time_t until = make_timeout_time_ms(1000);
        if (cmd(8, 0x1aa) == 1) {                   // SD v2
            uint8_t ocr[4];
            for (int i = 0; i < 4; i++) ocr[i] = xfer(0xff);
            if (ocr[2] == 0x01 && ocr[3] == 0xaa) {
                while (!time_reached(until) && cmd(0x80 | 41, 1u << 30)) {}
                if (!time_reached(until) && cmd(58, 0) == 0) {
                    for (int i = 0; i < 4; i++) ocr[i] = xfer(0xff);
                    block_addr = (ocr[0] & 0x40) != 0;
                    status = 0;
                }
            }
        } else {                                    // SD v1 / MMC
            const uint8_t c = cmd(0x80 | 41, 0) <= 1 ? (0x80 | 41) : 1;
            while (!time_reached(until) && cmd(c, 0)) {}
            if (!time_reached(until) && cmd(16, 512) == 0) status = 0;
        }
    }
    deselect();
    if (status == 0) spi_set_baudrate(SD_SPI, 25 * 1000 * 1000);
    return status;
}

DSTATUS disk_status(BYTE drv)
{
    return drv ? STA_NOINIT : status;
}

DRESULT disk_read(BYTE drv, BYTE *buf, LBA_t sector, UINT count)
{
    if (drv || !count) return RES_PARERR;
    if (status & STA_NOINIT) return RES_NOTRDY;
    const uint32_t a = block_addr ? (uint32_t)sector : (uint32_t)sector * 512;
    bool ok;
    if (count == 1) {
        ok = cmd(17, a) == 0 && read_block(buf, 512);
    } else {
        ok = cmd(18, a) == 0;
        while (ok && count) {
            ok = read_block(buf, 512);
            buf += 512;
            count--;
        }
        cmd(12, 0);
    }
    deselect();
    return ok ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE drv, const BYTE *buf, LBA_t sector, UINT count)
{
    if (drv || !count) return RES_PARERR;
    if (status & STA_NOINIT) return RES_NOTRDY;
    const uint32_t a = block_addr ? (uint32_t)sector : (uint32_t)sector * 512;
    bool ok;
    if (count == 1) {
        ok = cmd(24, a) == 0 && write_block(buf, 0xfe);
    } else {
        cmd(0x80 | 23, count);
        ok = cmd(25, a) == 0;
        while (ok && count) {
            ok = write_block(buf, 0xfc);
            buf += 512;
            count--;
        }
        if (!write_block(NULL, 0xfd)) ok = false;
    }
    deselect();
    return ok ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE drv, BYTE ctrl, void *buf)
{
    if (drv) return RES_PARERR;
    if (status & STA_NOINIT) return RES_NOTRDY;
    switch (ctrl) {
    case CTRL_SYNC: {
        const bool ok = select_card();
        deselect();
        return ok ? RES_OK : RES_ERROR;
    }
    case GET_SECTOR_SIZE: *(WORD *)buf = 512; return RES_OK;
    case GET_BLOCK_SIZE: *(DWORD *)buf = 1; return RES_OK;
    default: return RES_PARERR;
    }
}

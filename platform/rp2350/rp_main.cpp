/*
ESP32-QL, the RP2350 port (Waveshare RP2350-PiZero): the start-up. Core 0
runs the emulator as on the ESP32 (app_main: QLemu::setup, QLemu::loop) and
the USB keyboard; core 1 the DVI picture (rp_dvi.cpp).

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"

extern "C" void app_main();

// The emulator's stack: 32 KB (the SDK's core 0 stack is 4 KB; ESPectrum's
// OSD and file dialogs want more: 8 KB on the ESP32 and some margin)
#define EMU_STACK_BYTES (32 * 1024)
static uint64_t emu_stack[EMU_STACK_BYTES / 8];

static void __attribute__((noreturn, noinline)) run_on_stack(void (*fn)(void), void *top)
{
    __asm volatile(
        "mov sp, %0\n"
        "blx %1\n"
        "1: b 1b\n"
        :: "r"(top), "r"(fn) : "memory");
    __builtin_unreachable();
}
extern "C" void rp_usb_init(void);
extern "C" void rp_dvi_start(void);

extern "C" {
#include "dvi.h"
#include "dvi_timing.h"
}

int main()
{
    // clk_sys is the DVI's bit clock: 252 MHz, 640x480 at 60 Hz; with the
    // keyboard on PIO-USB 240 MHz (what it wants), 640x480 at 57 Hz
    vreg_set_voltage(VREG_VOLTAGE_1_20);
    sleep_ms(10);
    set_sys_clock_khz(QL_DVI_TIMING.bit_clk_khz, true);
    stdio_init_all();
    printf("\nESP32-QL on the RP2350 (clk_sys %lu Hz)\n", (unsigned long)clock_get_hz(clk_sys));

    rp_usb_init();          // (before core 1 starts: PIO-USB's alarm pool's set-up syncs the cores)
    rp_dvi_start();

    run_on_stack(app_main, emu_stack + EMU_STACK_BYTES / 8);
}

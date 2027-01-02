/*
ESP32-QL, the RP2350 port: the USB keyboard, on the RP2350's own USB port
(the board's native USB-C, as pico-zxspectrum does), or with QL_USB_PIO on
the PIO-USB port (Pico-PIO-USB). TinyUSB's host. Keyboards with the boot
protocol send boot reports; the others (HID protocol "none") have their
report descriptor read for the keyboard's report ID, which is then taken
off their reports, whose layout is the boot report's in practice. The
reports become key presses and releases by HID usage (pc_keyboard.cpp turns them into FabGL's virtual keys, as the PC
port does with SDL's scancodes, which are the same numbers). The OSD's
menus get the keys' repeats (the QL repeats its keys itself).

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "tusb.h"
#ifdef QL_USB_PIO
#include "pio_usb.h"
#endif
#include "pico/stdlib.h"
#include "hardware/clocks.h"

#include "fabgl.h"
#include "Video.h"

#include <string.h>

static bool started = false;
static uint8_t prev_keys[6];
static uint8_t prev_mod = 0;
static bool caps = false;
static uint8_t kbd_addr = 0, kbd_inst = 0;

// the key held for the OSD's repeat
static uint8_t rep_key = 0;
static uint64_t rep_at = 0;

extern "C" void rp_usb_init(void)
{
#ifdef QL_USB_PIO
    pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
    cfg.pin_dp = QL_USB_PIN_DP;
    cfg.pio_tx_num = 1;
    cfg.pio_rx_num = 1;
    cfg.tx_ch = 11;                 // (a DMA channel the DVI and the sound do not claim)
    tuh_configure(BOARD_TUH_RHPORT, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg);
#endif
    tuh_init(BOARD_TUH_RHPORT);
    started = true;
    printf("USB host on root port %d\n", BOARD_TUH_RHPORT);
}

static bool shift_down() { return (prev_mod & 0x22) != 0; }
static bool ctrl_down() { return (prev_mod & 0x11) != 0; }
static bool alt_down() { return (prev_mod & 0x44) != 0; }

static void key(uint8_t usage, bool down)
{
    if (usage == 0x39 && down) caps = !caps;        // CAPS LOCK
    pc_keyboard_event(usage, down, shift_down(), ctrl_down(), alt_down(), caps);
}

extern "C" void rp_usb_poll(void)
{
    if (!started) return;
    tuh_task();
    // the OSD's repeat: 400 ms, then every 60 ms
    if (rep_key && VIDEO::OSD && time_us_64() >= rep_at) {
        key(rep_key, true);
        rep_at = time_us_64() + 60000;
    }
}

// ---------------------------------------------------------------------------
// TinyUSB's HID host callbacks
// ---------------------------------------------------------------------------
// a keyboard interface without the boot protocol: its report ID (-1: not a keyboard)
#define MAX_ITF 8
static struct { uint8_t addr, inst; int16_t report_id; } itfs[MAX_ITF];

static int kbd_report_id(uint8_t addr, uint8_t inst)
{
    for (auto &i : itfs) if (i.addr == addr && i.inst == inst) return i.report_id;
    return -1;
}

extern "C" void tuh_hid_mount_cb(uint8_t addr, uint8_t inst, uint8_t const *desc, uint16_t len)
{
    const uint8_t proto = tuh_hid_interface_protocol(addr, inst);
    printf("USB HID %u/%u: protocol %u\n", addr, inst, proto);
    if (proto == HID_ITF_PROTOCOL_KEYBOARD) {
        kbd_addr = addr;
        kbd_inst = inst;
        printf("USB keyboard (boot protocol) at %u/%u\n", addr, inst);
    } else if (proto == HID_ITF_PROTOCOL_NONE) {
        tuh_hid_report_info_t info[4];
        const uint8_t n = tuh_hid_parse_report_descriptor(info, 4, desc, len);
        for (uint8_t r = 0; r < n; r++) {
            if (info[r].usage_page == HID_USAGE_PAGE_DESKTOP && info[r].usage == HID_USAGE_DESKTOP_KEYBOARD) {
                for (auto &i : itfs)
                    if (i.addr == 0) {
                        i.addr = addr;
                        i.inst = inst;
                        i.report_id = (n > 1 || info[r].report_id) ? info[r].report_id : 0;
                        break;
                    }
                kbd_addr = addr;
                kbd_inst = inst;
                printf("USB keyboard (report ID %u) at %u/%u\n", info[r].report_id, addr, inst);
                break;
            }
        }
    }
    tuh_hid_receive_report(addr, inst);
}

extern "C" void tuh_hid_umount_cb(uint8_t addr, uint8_t inst)
{
    for (auto &i : itfs) if (i.addr == addr && i.inst == inst) i.addr = 0;
    if (addr == kbd_addr && inst == kbd_inst) {
        // its keys up
        for (int i = 0; i < 8; i++) if (prev_mod & (1 << i)) { prev_mod &= ~(1 << i); key(0xe0 + i, false); }
        for (int i = 0; i < 6; i++) if (prev_keys[i]) key(prev_keys[i], false);
        memset(prev_keys, 0, sizeof prev_keys);
        rep_key = 0;
        kbd_addr = 0;
    }
}

extern "C" void tuh_hid_report_received_cb(uint8_t addr, uint8_t inst, uint8_t const *report, uint16_t len)
{
    // the keyboard's report: a boot report, or (no boot protocol) one after its report ID
    bool is_kbd = tuh_hid_interface_protocol(addr, inst) == HID_ITF_PROTOCOL_KEYBOARD;
    if (!is_kbd) {
        const int id = kbd_report_id(addr, inst);
        if (id == 0) is_kbd = true;
        else if (id > 0 && len >= 1 && report[0] == id) { is_kbd = true; report++; len--; }
    }
    hid_keyboard_report_t kr = {0, 0, {0}};
    if (is_kbd && len >= 3) {
        memcpy(&kr, report, len < sizeof kr ? len : sizeof kr);
        const hid_keyboard_report_t *r = &kr;
        // the modifiers (their usages 0xe0-0xe7)
        for (int i = 0; i < 8; i++) {
            const uint8_t bit = 1 << i;
            if ((r->modifier ^ prev_mod) & bit) {
                const bool down = (r->modifier & bit) != 0;
                if (down) prev_mod |= bit; else prev_mod &= ~bit;
                key(0xe0 + i, down);
            }
        }
        if (r->keycode[0] != 1) {           // (1: too many keys at once, the report ignored)
            // released: in the last report, not in this one
            for (int i = 0; i < 6; i++) {
                const uint8_t k = prev_keys[i];
                if (k && !memchr(r->keycode, k, 6)) {
                    key(k, false);
                    if (k == rep_key) rep_key = 0;
                }
            }
            // pressed: in this one, not in the last
            for (int i = 0; i < 6; i++) {
                const uint8_t k = r->keycode[i];
                if (k && !memchr(prev_keys, k, 6)) {
                    key(k, true);
                    rep_key = k;
                    rep_at = time_us_64() + 400000;
                }
            }
            memcpy(prev_keys, r->keycode, 6);
        }
    }
    tuh_hid_receive_report(addr, inst);
}

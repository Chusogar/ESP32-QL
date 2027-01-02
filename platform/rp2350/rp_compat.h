/*
ESP32-QL, the RP2350 port (Waveshare RP2350-PiZero): included before every
source file.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#ifndef RP_COMPAT_H
#define RP_COMPAT_H

#define QL_RP2350 1
#define QL_NO_TASKS 1           // no threads: the sound straight to the PWM's ring
#define QL_MDV_ON_DEMAND 1      // cartridges read from the card a sector at a time

#define MOUNT_POINT_SD "/sd"

// the DVI's timing, whose bit clock is clk_sys: 640x480 at 60 Hz (252 MHz),
// or with the keyboard on PIO-USB (which wants 120 or 240 MHz) at 57 Hz
#ifdef QL_USB_PIO
#define QL_DVI_TIMING dvi_timing_640x480p_57hz_240mhz
#else
#define QL_DVI_TIMING dvi_timing_640x480p_60hz
#endif

#ifdef __cplusplus
extern "C" {
#endif
// the PIO-USB keyboard's work: called while the emulator waits (rp_usb.c)
void rp_usb_poll(void);
#ifdef __cplusplus
}
#endif

#endif

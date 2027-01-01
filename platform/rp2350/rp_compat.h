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

#ifdef __cplusplus
extern "C" {
#endif
// the PIO-USB keyboard's work: called while the emulator waits (rp_usb.c)
void rp_usb_poll(void);
#ifdef __cplusplus
}
#endif

#endif

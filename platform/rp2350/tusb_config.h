// ESP32-QL, the RP2350 port: TinyUSB as a host (the keyboard): on the
// RP2350's own USB port (root port 0, the board's native USB-C), or with
// QL_USB_PIO on the PIO-USB port (root port 1, Pico-PIO-USB)
#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#ifndef CFG_TUSB_MCU
#define CFG_TUSB_MCU OPT_MCU_RP2040
#endif
#define CFG_TUSB_OS OPT_OS_PICO

#define CFG_TUD_ENABLED 0
#define CFG_TUH_ENABLED 1
#ifdef QL_USB_PIO
#define CFG_TUH_RPI_PIO_USB 1
#define BOARD_TUH_RHPORT 1
#else
#define CFG_TUH_RPI_PIO_USB 0
#define BOARD_TUH_RHPORT 0
#endif

#define CFG_TUH_ENUMERATION_BUFSIZE 512
#define CFG_TUH_HUB 1
#define CFG_TUH_DEVICE_MAX (CFG_TUH_HUB ? 4 : 1)
#define CFG_TUH_HID 4
#define CFG_TUH_HID_EPIN_BUFSIZE 64
#define CFG_TUH_HID_EPOUT_BUFSIZE 64

#endif

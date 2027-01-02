# ESP32-QL

A Sinclair QL emulator for the ESP32, built for the **Lilygo TTGO VGA32**
board (ESP32 with PSRAM, VGA output, two PS/2 connectors, a micro-SD slot and
an audio jack). It also runs on the PC (Windows, Linux) and on the
**Waveshare RP2350-PiZero** (HDMI/DVI, USB keyboard), from the same sources.

![Panama Joe, booted from mdv1_](docs/screenshots/ql.png)

It is the QL driver of [cMESYS](https://github.com/Chusogar/cMESYS), rebuilt
on the architecture, components and GUI of
[ESPectrum](https://github.com/EremusOne/ESPectrum): its main loop and audio
task, FabGL's ULP PS/2 driver, bitluni's VGA library, its OSD menus and file
browser, its NVS configuration and its three languages (English, Spanish,
Portuguese).

## Screenshots

The OSD is the same on the three machines (these are the PC port's, whose
window shows the VGA's framebuffer as it is).

| | |
| --- | --- |
| ![The main menu (F12)](docs/screenshots/main.png) | ![Microdrives: mdv1_'s menu](docs/screenshots/microdrives.png) |
| The main menu (F12) | Microdrives: insert, boot or eject |
| ![Machine, RAM](docs/screenshots/ram.png) | ![Options, Volume](docs/screenshots/options.png) |
| Machine, RAM | Options, Volume |
| ![The file browser (F6)](docs/screenshots/filedialog.png) | ![Help](docs/screenshots/help.png) |
| The file browser (F6), with a file's details | Help: the keys |
| ![Disks, in Spanish](docs/screenshots/es_disks.png) | ![Machine, Start-up, in Spanish](docs/screenshots/es_machine.png) |
| Disks (Spanish) | Machine, Start-up (Spanish) |
| ![About](docs/screenshots/about.png) | ![Panama Joe](docs/screenshots/ql.png) |
| About | A cartridge booted (F1, auto-boot) |

## What is emulated

- The 68008 CPU (Musashi) at the QL's speed, 50 Hz frames
- The 8049 IPC (keyboard, sound, serial), running its own ROM
- The ZX8302 (clock, interrupts, microdrive control) and the ZX8301 (video:
  512x256 4-colour and 256x256 8-colour modes, flashing)
- 128 KB, 640 KB or 896 KB of RAM
- Two microdrives (`mdv1_`, `mdv2_`) with QLAY `.mdv` cartridges
- `WIN1_` (QXL.WIN hard-disk images) and `FLP1_` (QL floppy images) on the SD
  card
- The QL's beeper, on the board's audio jack

## The SD card

```
/ql/ql.zip          MAME's QL ROM set (the JS ROM and the IPC's 8049 ROM)
/ql/                or: js.rom (48 KB) and ipc.rom (2 KB, ipc8049.ic24)
/ql/shots/          screenshots (Print Screen), made by the emulator
```

The ROMs are looked for in `/ql/`, `/roms/ql/`, `/roms/` and `/`, in that
order. They are not included: they are copyrighted. Without them the
emulator starts and says what is missing. Another 48 KB system ROM
(Minerva...) can be chosen from anywhere on the card in Machine, System ROM.

Cartridges (`.mdv`), disk images (QXL.WIN, `.img`, `.dsk`) and ROMs can be
in any folder: the file browser starts at the card's root and remembers the
last folder of each kind (for example `/ql/mdv/` and `/ql/disks/`).

## Keys

| Key | Action |
| --- | --- |
| F1 – F5 | the QL's F1 – F5 |
| F6 / F7 | choose the cartridge in `mdv1_` / `mdv2_` |
| F8 | choose the WIN / FLP disk image |
| F9 / F10 | volume down / up |
| F11 | reset the QL |
| F12 | the menu |
| Ctrl+F12 | reset the ESP32 |
| Print Screen | screenshot (BMP) |
| Pause | pause |
| Backspace / Delete | CTRL+LEFT / CTRL+RIGHT (the QL's delete keys) |

The PC keyboard is mapped by position (US layout). The keyboard can be on
either PS/2 connector: *Auto* finds it, or choose the connector in Options.

## The menu (F12)

- **Microdrives**: insert (and boot) or eject `mdv1_` and `mdv2_`
- **Disks**: mount or eject a WIN / FLP image
- **Machine**: RAM, the system ROM (Auto or a file), the start-up mode (F1
  monitor, F2 TV or the QL's prompt) and auto-boot
- **Options**: language, volume, the PS/2 port, scanlines, the picture's
  position, the speed statistics
- **Reset**: the QL (soft or with its media out) or the ESP32
- **Help** and **About**

The settings are kept in the ESP32's NVS.

## Limits

- Microdrive cartridges are read-only: what the QL writes to them stays in
  memory until they are ejected or the QL is reset.
- WIN / FLP images are read-only.
- No serial ports, network or joystick yet.

## Building

ESP-IDF 5.3:

```
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Options:

- `idf.py -DQL_ROMS_DIR=<dir> build`: the ROMs in `<dir>` (MAME's `ql.zip`,
  its files, or `js.rom` + `ipc.rom`) built into the firmware, so the QL
  starts without an SD card. In *Auto*, the built-in ROMs come first. The
  generated file stays in the build directory: never commit it, the ROMs
  are copyrighted.
- `idf.py -DQL_DIAG=1 build`: the diagnostic build (a 5 s pause before the
  QL starts, the speed shown on screen, a frame log on the serial port).

The start-up's steps are written on the screen as they happen (SD card,
PS/2 keyboard, ROMs...): when the screen stays still, the last line says
how far it got.

The VGA mode is 1024x768 at 60 Hz, each QL pixel two dots wide and three
lines high (or two lines and a black one with scanlines on).

## The PC port (Windows, Linux)

`platform/pc` builds the same emulator (the same sources: the QL's core,
ESPectrum's OSD, menus, file browser and settings) for the PC, on SDL2. The
ESP32's parts are replaced: a window instead of the VGA (1024x768, each QL
pixel 2x3, scanlines too), the PC's sound instead of the PWM, the PC's
keyboard instead of the PS/2 one, the folder `sd` next to the program instead
of the SD card, and `esp32-ql.ini` instead of the NVS.

- **Windows**: `esp32-ql.exe`, one file (SDL2 linked in). Put the ROMs in
  `sd\ql\` (or build them in), the cartridges and disk images anywhere in
  `sd\`.
- Alt+Enter: full screen. Ctrl+F12 restarts the program. The other keys are
  the ESP32's.

Building:

```
# Windows, cross-compiled with MinGW-w64 (or natively with MSYS2's MinGW-w64)
cmake -S platform/pc -B build-win -DCMAKE_TOOLCHAIN_FILE=platform/pc/mingw-w64.cmake \
      -DSDL2_PREFIX=<SDL2-devel-2.30.x-mingw>/x86_64-w64-mingw32 [-DQL_ROMS_DIR=<dir>]
cmake --build build-win

# Linux (libsdl2-dev)
cmake -S platform/pc -B build-pc [-DQL_ROMS_DIR=<dir>]
cmake --build build-pc
```

For tests: `--key <seconds> <key>` presses a key (SDL's names: `F12`,
`Return`, `A`, `Shift+-`...) and `--screenshot <file.bmp> <seconds>` saves
the picture and ends the program.

## The RP2350 port (Waveshare RP2350-PiZero)

`platform/rp2350` builds the same emulator for the
[Waveshare RP2350-PiZero](https://www.waveshare.com/wiki/RP2350-PiZero)
(RP2350B, 520 KB of SRAM, 16 MB of flash, no PSRAM) on the pico-sdk:

| | |
| --- | --- |
| Picture | the mini HDMI (DVI) port: 640x480 at 60 Hz, the QL's 512x256 centred and stretched to 480 lines. PicoDVI's libdvi on PIO (the port is on GPIO 32-39, out of the HSTX's reach), its TMDS encoded on core 1 by the RP2350's own encoder (in the SIO; each 2-bit channel at most 0xc0, 75 % brightness) |
| Keyboard | a USB keyboard on the board's native USB-C port (the RP2350's own USB, as a host: TinyUSB), through a USB-C OTG adapter; the board powered from its other USB-C port. Boot-protocol keyboards and those whose reports carry an ID. (`-DQL_USB_PIO=ON`: on the PIO-USB port instead, GPIO 28/29, with Pico-PIO-USB, at 57 Hz) |
| SD card | the microSD slot (SPI1: SCK 30, MOSI 31, MISO 40, CS 43), FatFs, the same folders as the ESP32's; the settings in `/ql/esp32-ql.ini` |
| Sound | PWM on GPIO 20 (the 40-pin header): an RC filter (1 kΩ, 10 nF) and an amplifier |
| RAM | 128 KB (no PSRAM: no expansion) |
| Microdrives | read from the card a sector at a time (no room for a 171 KB image) |

clk_sys is 252 MHz: the DVI's bit clock (240 MHz with PIO-USB, which needs
it). Core 0 runs
the emulator (on its own 32 KB stack) and the USB, core 1 only the picture,
from RAM.

Building (pico-sdk 2.1 or later):

```
cmake -S platform/rp2350 -B build-rp2350 -DPICO_SDK_PATH=<pico-sdk> [-DQL_ROMS_DIR=<dir>]
cmake --build build-rp2350
# the keyboard on the PIO-USB port: -DQL_USB_PIO=ON -DPICO_PIO_USB_PATH=<Pico-PIO-USB 0.6.1>
```

To flash `esp32-ql.uf2`: hold BOOT, connect the board's native USB-C port
and copy the file to the `RP2350` drive.

Not yet tested on the board: the emulator's speed there (Musashi's tables
are in flash, behind a 16 KB cache) is still to be measured.

## Credits

- **ESPectrum**: Víctor Iborra [Eremus] and David Crespo [dcrespo3d], GPL v3 —
  the architecture, the OSD, the file dialogs, the configuration, the
  messages
- **FabGL**: Fabrizio Di Vittorio, GPL v3 — the PS/2 controller and keyboard
- **ESP32Lib**: bitluni, CC BY-SA 4.0 — the VGA output
- **pwm_audio**: Espressif Systems, Apache 2.0 — the audio output
- **miniz**: Rich Geldreich, MIT — the ROM zip's inflater
- **SDL2**: Sam Lantinga, zlib — the PC port's window, sound and keyboard
- **PicoDVI** (libdvi): Luke Wren, BSD 3-Clause — the RP2350 port's DVI
  (`platform/rp2350/libdvi`, modified)
- **Pico-PIO-USB**: sekigon-gonnoc, MIT, and **TinyUSB**: Ha Thach, MIT —
  the RP2350 port's USB keyboard
- **FatFs**: ChaN (its own BSD-style license) — the RP2350 port's SD card
- **Musashi**: Karl Stenerud — the 68000 core
- **cMESYS**: the QL's hardware emulation (IPC, ZX8301, ZX8302,
  microdrives, WIN / FLP)

The files taken from ESPectrum, FabGL and pwm_audio say how they were
modified.

## License

GNU General Public License v3 or later (see `LICENSE`). The VGA library
(`src/ESP32Lib`) is CC BY-SA 4.0, pwm_audio is Apache 2.0, libdvi
(`platform/rp2350/libdvi`) is BSD 3-Clause and FatFs (`platform/rp2350/fatfs`)
has its own BSD-style license, as their files say.

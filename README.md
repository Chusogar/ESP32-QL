# ESP32-QL

A Sinclair QL emulator for the ESP32, built for the **Lilygo TTGO VGA32**
board (ESP32 with PSRAM, VGA output, two PS/2 connectors, a micro-SD slot and
an audio jack).

It is the QL driver of [cMESYS](https://github.com/Chusogar/cMESYS), rebuilt
on the architecture, components and GUI of
[ESPectrum](https://github.com/EremusOne/ESPectrum): its main loop and audio
task, FabGL's ULP PS/2 driver, bitluni's VGA library, its OSD menus and file
browser, its NVS configuration and its three languages (English, Spanish,
Portuguese).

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

## Credits

- **ESPectrum**: Víctor Iborra [Eremus] and David Crespo [dcrespo3d], GPL v3 —
  the architecture, the OSD, the file dialogs, the configuration, the
  messages
- **FabGL**: Fabrizio Di Vittorio, GPL v3 — the PS/2 controller and keyboard
- **ESP32Lib**: bitluni, CC BY-SA 4.0 — the VGA output
- **pwm_audio**: Espressif Systems, Apache 2.0 — the audio output
- **miniz**: Rich Geldreich, MIT — the ROM zip's inflater
- **SDL2**: Sam Lantinga, zlib — the PC port's window, sound and keyboard
- **Musashi**: Karl Stenerud — the 68000 core
- **cMESYS**: the QL's hardware emulation (IPC, ZX8301, ZX8302,
  microdrives, WIN / FLP)

The files taken from ESPectrum, FabGL and pwm_audio say how they were
modified.

## License

GNU General Public License v3 or later (see `LICENSE`). The VGA library
(`src/ESP32Lib`) is CC BY-SA 4.0 and pwm_audio is Apache 2.0, as their
headers say.

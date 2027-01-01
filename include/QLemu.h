/*

ESP32-QL, a Sinclair QL emulator for Espressif ESP32 SoC

Built on the architecture and components of ESPectrum:
Copyright (c) 2023-2025 Víctor Iborra [Eremus] and 2023 David Crespo [dcrespo3d]
https://github.com/EremusOne/ESPectrum

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

*/

#ifndef QLemu_h
#define QLemu_h

#include <string>
#include "fabgl.h"

using namespace std;

#define EMU_VERSION "1.0"

#define ESP_VOLUME_MAX 16

// The QL's frame: 7.5 MHz / 149760 cycles = 50.08 Hz
#define QL_FRAME_US 19968

class QLemu
{
public:

    static void setup();
    [[noreturn]] static void loop();

    // The QL from its reset (ROMs, RAM size and media as Config says)
    static void reset();
    // The ROMs again (the OSD's ROM menu): false if they are not on the card
    static bool reloadROMs();
    static void applyRAM();

    // Media (paths on the SD card): mdv1 (drive 0) / mdv2 (1), a QXL.WIN
    // (win1_) or a floppy disk image (flp1_). boot: reset the QL and run its BOOT.
    static bool insertMDV(int drive, const string &path, bool boot);
    static void ejectMDV(int drive);
    static bool mountDisk(const string &path);       // .win / .img (by its header)
    static void ejectDisk();
    static string mdvName(int drive);
    static string diskName();

    // PS/2 keyboard (FabGL)
    static fabgl::PS2Controller PS2Controller;
    static bool ps2kbd;
    static uint8_t ps2_port_used;                     // 1 or 2 (0: none)
    static bool readKbd(fabgl::VirtualKeyItem *Nextkey);
    static void processKeyboard();
    static void releaseKeys();                         // all the QL's keys up (after the OSD)

    // Audio (pwm_audio on GPIO 25)
    static void setVolume(uint8_t vol);
    static uint8_t aud_volume;

    static void showMemInfo(const char *caption = "");

    // Run time
    static bool romsOK;
    static bool paused;
    static int64_t elapsed, idle;
    static uint32_t frames;
    static float fps;
    static float cpu_pct;

private:
    static void audioTask(void *unused);
};

#endif

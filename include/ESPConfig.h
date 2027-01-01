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

#ifndef ESPConfig_h
#define ESPConfig_h

#include <string>
#include <inttypes.h>

using namespace std;

// RAM sizes (Config::ram)
#define QL_RAM_128K 0
#define QL_RAM_640K 1
#define QL_RAM_896K 2

// Start-up (Config::boot): the key pressed at QDOS's "F1 monitor / F2 TV" prompt
#define QL_BOOT_F1   0
#define QL_BOOT_F2   1
#define QL_BOOT_NONE 2

// PS/2 keyboard port (Config::ps2_port)
#define PS2_PORT_AUTO 0
#define PS2_PORT_1    1      // the keyboard connector (CLK 33, DATA 32)
#define PS2_PORT_2    2      // the mouse connector (CLK 26, DATA 27)

#define NO_FILE "none"

class Config
{
public:

    static void load();
    static void save();
    static void save(string value);

    // Machine
    static uint8_t ram;             // QL_RAM_*
    static string romFile;          // "Auto" (ql.zip / js.rom on the SD card) or a .rom file's path
    static uint8_t boot;            // QL_BOOT_*
    static bool autoboot;           // run mdv1_ / win1_ / flp1_ BOOT at start-up

    // Media at start-up (paths on the SD card, NO_FILE: none)
    static string mdv1;
    static string mdv2;
    static string win;
    static string flp;

    // Options
    static uint8_t lang;            // 0 English, 1 Español, 2 Português
    static uint8_t volume;          // 0-16 (pwm_audio's -16..0 dB steps + 16)
    static uint8_t ps2_port;        // PS2_PORT_*
    static bool scanlines;
    static int8_t CenterH;
    static int8_t CenterV;
    static bool StartMsg;           // the welcome message (the first start)
    static bool slog_on;            // log on the serial port
    static bool ShowStats;          // CPU / FPS on the screen's bottom line

    // File dialogs' state (by file type: FileUtils::fileTypes)
    static string MDV_Path;
    static string DSK_Path;         // WIN and FLP images
    static string ROM_Path;
    static uint16_t MDV_begin_row, MDV_focus, DSK_begin_row, DSK_focus, ROM_begin_row, ROM_focus;
    static uint8_t MDV_fdMode, DSK_fdMode, ROM_fdMode;
    static string MDV_fileSearch, DSK_fileSearch, ROM_fileSearch;

    // At run time (not saved)
    static uint8_t esp32rev;
    static uint32_t psram_size;     // KB

};

#endif // ESPConfig_h

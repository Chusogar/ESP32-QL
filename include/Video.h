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

#ifndef VIDEO_h
#define VIDEO_h

#include <inttypes.h>
#include "ESP32Lib/VGA/VGA6Bit.h"
#include "hardpins.h"

#define QL_W 512
#define QL_H 256

// The OSD's colours (ESPectrum's 6-bit RRGGBB values: B5-4 G3-2 R1-0), the
// sync bits added at run time (zxColor)
#define BLACK       0b00000000
#define BLUE        0b00100000
#define RED         0b00000010
#define MAGENTA     0b00100010
#define GREEN       0b00001000
#define CYAN        0b00101000
#define YELLOW      0b00001010
#define WHITE       0b00101010
#define BRI_BLACK   0b00000000
#define BRI_BLUE    0b00110000
#define BRI_RED     0b00000011
#define BRI_MAGENTA 0b00110011
#define BRI_GREEN   0b00001100
#define BRI_CYAN    0b00111100
#define BRI_YELLOW  0b00001111
#define BRI_WHITE   0b00111111
#define ORANGE      0b00000111
#define NUM_OSD_COLORS 17

const int redPins[] = {RED_PINS_6B};
const int grePins[] = {GRE_PINS_6B};
const int bluPins[] = {BLU_PINS_6B};

// ESPectrum's colour numbers (0-7 normal, 8-15 bright, 16 orange) for the OSD
#define zxColor(color, bright) VIDEO::osd_colors[(bright) ? (color) + 8 : (color)]

class VIDEO
{
public:

    static void Init();
    static void Reset();

    // The QL's picture: the rows written since the last frame (all if full)
    static void Render(bool full);
    // The stats line at the bottom (Config::ShowStats)
    static void DrawStats(const char *line);
    static void BootStep(const char *fmt, ...);   // a line of the start-up's log on the screen (and the serial port)

    static VGA6Bit vga;
    static uint16_t osd_colors[NUM_OSD_COLORS];
    static uint8_t ql_colors[8];        // the ZX8301's colour numbers (G R B) -> VGA

    static uint32_t *SaveRect;          // the screen under the OSD's windows
    static uint8_t OSD;                 // an OSD window / message is up (no QL redraw under it)
    static uint32_t framecnt;
    static bool full_redraw;            // repaint the whole picture next frame

};

#endif // VIDEO_h

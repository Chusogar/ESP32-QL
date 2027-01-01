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

#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "esp_heap_caps.h"
#include "esp_attr.h"
#include "Video.h"
#include "ESPConfig.h"
#include "OSDMain.h"
#include "messages.h"

extern Font Font6x8;

extern "C" {
#include "ql_core.h"
#include "zx8301.h"
}

VGA6Bit VIDEO::vga;
uint16_t VIDEO::osd_colors[NUM_OSD_COLORS] = {
    BLACK, BLUE, RED, MAGENTA, GREEN, CYAN, YELLOW, WHITE,
    BRI_BLACK, BRI_BLUE, BRI_RED, BRI_MAGENTA, BRI_GREEN, BRI_CYAN, BRI_YELLOW, BRI_WHITE, ORANGE
};
uint8_t VIDEO::ql_colors[8];
uint32_t *VIDEO::SaveRect = NULL;
uint8_t VIDEO::OSD = 0;
uint32_t VIDEO::framecnt = 0;
bool VIDEO::full_redraw = true;

// (the VGA's DMA runs without interrupts: the emulation keeps time by the
// audio's buffer, as ESPectrum's standard VGA modes)
IRAM_ATTR void VGA6Bit::interrupt(void *arg) {}

void VIDEO::Init() {

    const int mode = Config::scanlines ? VMODE_QL_SCANLINES : VMODE_QL;
    OSD::scrW = vidmodes[mode][vmodeproperties::hRes];
    OSD::scrH = vidmodes[mode][vmodeproperties::vRes] / vidmodes[mode][vmodeproperties::vDiv];

    vga.CenterH = Config::CenterH;
    vga.CenterV = Config::CenterV;
    vga.VGA6Bit_useinterrupt = false;
    vga.init(mode, redPins, grePins, bluPins, HSYNC_PIN, VSYNC_PIN);

    for (int i = 0; i < NUM_OSD_COLORS; i++) osd_colors[i] = (osd_colors[i] & vga.RGBAXMask) | vga.SBits;

    // the ZX8301's colours: G R B, full intensity
    for (int c = 0; c < 8; c++)
        ql_colors[c] = ((c & 2) ? 0x03 : 0) | ((c & 4) ? 0x0c : 0) | ((c & 1) ? 0x30 : 0) | vga.SBits;

    // the screen under the OSD's windows (ESPectrum's SaveRect): the largest
    // window, in the PSRAM when there is one
    SaveRect = (uint32_t *)heap_caps_malloc(0x12000, MALLOC_CAP_SPIRAM | MALLOC_CAP_32BIT);
    if (!SaveRect) SaveRect = (uint32_t *)heap_caps_malloc(0x9000, MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT);

    vga.setFont(Font6x8);
    vga.setCodepage(LANGCODEPAGE[Config::lang]);

    Reset();

}

void VIDEO::Reset() {

    vga.fillRect(0, 0, OSD::scrW, OSD::scrH, ql_colors[0]);
    full_redraw = true;
    framecnt = 0;

}

// One row of the QL's picture into the framebuffer: the ZX8301's colour
// numbers (zx8301_render_row: modes 4 and 8, flash), 4 pixels a word in the
// DMA's byte order (2, 3, 0, 1)
static IRAM_ATTR void render_row(const uint8_t *scr, uint8_t ctrl, bool flash, int y)
{
    static uint8_t px[QL_W] __attribute__((aligned(4)));
    zx8301_render_row(scr, ctrl, flash, y, px);
    uint32_t *d = (uint32_t *)VIDEO::vga.frameBuffer[y];
    const uint8_t *pal = VIDEO::ql_colors;
    for (int x = 0; x < QL_W; x += 4)
        *d++ = (uint32_t)pal[px[x + 2]] | ((uint32_t)pal[px[x + 3]] << 8) | ((uint32_t)pal[px[x]] << 16) |
               ((uint32_t)pal[px[x + 1]] << 24);
}

IRAM_ATTR void VIDEO::Render(bool full) {

    uint32_t rows[8];
    ql_take_dirty_rows(rows);
    if (OSD) return;                    // (the OSD's window is on it: after it closes, everything)
    if (full || full_redraw) {
        for (int i = 0; i < 8; i++) rows[i] = 0xffffffffu;
        full_redraw = false;
    }
    const uint8_t *scr = ql_screen();
    const uint8_t ctrl = ql_video_control();
    const bool flash = ql_flash();
    for (int w = 0; w < 8; w++) {
        uint32_t m = rows[w];
        while (m) {
            const int b = __builtin_ctz(m);
            m &= m - 1;
            render_row(scr, ctrl, flash, w * 32 + b);
        }
    }
    framecnt++;

}

// The start-up's steps, one line each from the top-left corner, white on
// blue: what was reached when the screen stays still (a hang, or a panic
// with the QL_DIAG build, which halts instead of restarting)
static int boot_row = 0;
void VIDEO::BootStep(const char *fmt, ...) {

    char line[80];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    printf("boot: %s\n", line);
    if (boot_row >= OSD::scrH / OSD_FONT_H) return;
    vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    vga.setCursor(2, boot_row * OSD_FONT_H);
    vga.print(line);
    boot_row++;

}

void VIDEO::DrawStats(const char *line) {

    // a line of 6x8 characters on the picture's last 8 rows (the QL repaints
    // them when it writes there: drawn again each second)
    const int w = strlen(line) * OSD_FONT_W;
    const int x = OSD::scrW - w - 2, y = OSD::scrH - OSD_FONT_H;
    vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    vga.setCursor(x, y);
    vga.print(line);

}

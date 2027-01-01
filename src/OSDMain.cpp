/*

ESPectrum, a Sinclair ZX Spectrum emulator for Espressif ESP32 SoC

Copyright (c) 2023-2025 Víctor Iborra [Eremus] and 2023 David Crespo [dcrespo3d]
https://github.com/EremusOne/ESPectrum

Based on ZX-ESPectrum-Wiimote
Copyright (c) 2020-2022 David Crespo [dcrespo3d]
https://github.com/dcrespo3d/ZX-ESPectrum-Wiimote

Based on previous work by Ramón Martinez and Jorge Fuertes
https://github.com/rampa069/ZX-ESPectrum

Original project by Pete Todd
https://github.com/retrogubbins/paseVGA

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

To Contact the dev team you can write to zxespectrum@gmail.com

*/

// ESP32-QL: modified from ESPectrum's OSDMain.cpp (2026-12): the Spectrum's
// menus replaced with the QL's (microdrives, WIN/FLP disks, machine, options).

#include "OSDMain.h"
#include "FileUtils.h"
#include "Video.h"
#include "QLemu.h"
#include "QLroms.h"
#include "messages.h"
#include "ESPConfig.h"
#include "CaptureBMP.h"
#include "pwm_audio.h"

#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_efuse.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "soc/efuse_reg.h"

#include "fabgl.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <string>

using namespace std;

#define MENU_REDRAW true
#define MENU_UPDATE false
#define OSD_ERROR true
#define OSD_NORMAL false

#define OSD_W 400
#define OSD_H 216
#define OSD_MARGIN 4

extern Font Font6x8;

uint8_t OSD::cols;                     // Maximum columns
uint8_t OSD::mf_rows;                  // File menu maximum rows
unsigned short OSD::real_rows;      // Real row count
uint8_t OSD::virtual_rows;             // Virtual maximum rows on screen
uint16_t OSD::w;                        // Width in pixels
uint16_t OSD::h;                        // Height in pixels
uint16_t OSD::x;                        // X vertical position
uint16_t OSD::y;                        // Y horizontal position
uint16_t OSD::prev_y[5];                // Y prev. position
unsigned short OSD::menu_prevopt = 1;
string OSD::menu;                   // Menu string
unsigned short OSD::begin_row = 1;      // First real displayed row
uint8_t OSD::focus = 1;                    // Focused virtual row
uint8_t OSD::last_focus = 0;               // To check for changes
unsigned short OSD::last_begin_row = 0; // To check for changes

uint8_t OSD::menu_level = 0;
bool OSD::menu_saverect = false;
unsigned short OSD::menu_curopt = 1;
unsigned int OSD::SaveRectpos = 0;

unsigned short OSD::scrW = 320;
unsigned short OSD::scrH = 240;

char OSD::stats_lin1[25]; // "CPU: 00000 / IDL: 00000 ";
char OSD::stats_lin2[25]; // "FPS:000.00 / FND:000.00 ";

// // X origin to center an element with pixel_width
unsigned short OSD::scrAlignCenterX(unsigned short pixel_width) { return (scrW / 2) - (pixel_width / 2); }

// // Y origin to center an element with pixel_height
unsigned short OSD::scrAlignCenterY(unsigned short pixel_height) { return (scrH / 2) - (pixel_height / 2); }

uint8_t OSD::osdMaxRows() { return (OSD_H - (OSD_MARGIN * 2)) / OSD_FONT_H; }
uint8_t OSD::osdMaxCols() { return (OSD_W - (OSD_MARGIN * 2)) / OSD_FONT_W; }
unsigned short OSD::osdInsideX() { return scrAlignCenterX(OSD_W) + OSD_MARGIN; }
unsigned short OSD::osdInsideY() { return scrAlignCenterY(OSD_H) + OSD_MARGIN; }

static const uint8_t click48[12]={ 0,8,32,32,32,32,32,32,32,32,8,0 };

static const uint8_t click128[116] = {   0,8,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
                                        32,32,8,0
                                    };

/* IRAM_ATTR */ void OSD::click() {

    // return;


    pwm_audio_set_volume(0);

    size_t written;

    pwm_audio_write((uint8_t *) click48, 12, &written,  5 / portTICK_PERIOD_MS);

    pwm_audio_set_volume((int8_t)QLemu::aud_volume - ESP_VOLUME_MAX);

}

void OSD::esp_hard_reset() {
    // RESTART ESP32
    esp_restart();
}

// // Cursor to OSD first row,col
void OSD::osdHome() { VIDEO::vga.setCursor(osdInsideX(), osdInsideY()); }

// // Cursor positioning
void OSD::osdAt(uint8_t row, uint8_t col) {
    if (row > osdMaxRows() - 1)
        row = 0;
    if (col > osdMaxCols() - 1)
        col = 0;
    unsigned short y = (row * OSD_FONT_H) + osdInsideY();
    unsigned short x = (col * OSD_FONT_W) + osdInsideX();
    VIDEO::vga.setCursor(x, y);
}

void OSD::drawWindow(uint16_t width, uint16_t height, string top, string bottom, bool clear) {

    unsigned short x = scrAlignCenterX(width);
    unsigned short y = scrAlignCenterY(height);
    if (clear) VIDEO::vga.fillRect(x, y, width, height, zxColor(0, 0));
    VIDEO::vga.rect(x, y, width , height , zxColor(0, 0));
    VIDEO::vga.rect(x + 1, y + 1, width - 2, height - 2, zxColor(7, 0));

    if (top != "") {
        VIDEO::vga.rect(x + 3, y + 3, width - 6, 9, zxColor(5, 0));
        VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(5, 0));
        VIDEO::vga.setFont(Font6x8);
        VIDEO::vga.setCursor(x + 3, y + 4);
        VIDEO::vga.print(top.c_str());
    }

    if (bottom != "") {
        VIDEO::vga.rect(x + 3, y + height - 12, width - 6, 9, zxColor(5, 0));
        VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(5, 0));
        VIDEO::vga.setFont(Font6x8);
        VIDEO::vga.setCursor(x + 3, y + height - 11);
        VIDEO::vga.print(bottom.c_str());
    }

}

void OSD::drawOSD(bool bottom_info) {
    unsigned short x = scrAlignCenterX(OSD_W);
    unsigned short y = scrAlignCenterY(OSD_H);
    VIDEO::vga.fillRect(x, y, OSD_W, OSD_H, zxColor(1, 0));
    VIDEO::vga.rect(x, y, OSD_W, OSD_H, zxColor(0, 0));
    VIDEO::vga.rect(x + 1, y + 1, OSD_W - 2, OSD_H - 2, zxColor(7, 0));
    VIDEO::vga.setTextColor(zxColor(0, 0), zxColor(5, 1));
    VIDEO::vga.setFont(Font6x8);
    osdHome();
    VIDEO::vga.print(OSD_TITLE);
    osdAt(osdMaxRows() - 1, 0);
    if (bottom_info) {
        string bottom_line;
#if defined(QL_RP2350)
        bottom_line = " RP2350-PiZero: DVI 640x480 (QL 512x256)  ESP32-QL ";
#elif defined(QL_PC)
        bottom_line = " PC port: window 1024x768 (QL 512x256)  ESP32-QL ";
#else
        bottom_line = " Video: VGA 1024x768 60 Hz (QL 512x256)  ESP32-QL ";
#endif
        VIDEO::vga.print(bottom_line.append(EMU_VERSION).c_str());
    } else VIDEO::vga.print(OSD_BOTTOM);
    osdHome();
}

void OSD::errorPanel(string errormsg) {
    unsigned short x = scrAlignCenterX(OSD_W);
    unsigned short y = scrAlignCenterY(OSD_H);

    if (Config::slog_on)
        printf((errormsg + "\n").c_str());

    VIDEO::vga.fillRect(x, y, OSD_W, OSD_H, zxColor(0, 0));
    VIDEO::vga.rect(x, y, OSD_W, OSD_H, zxColor(7, 0));
    VIDEO::vga.rect(x + 1, y + 1, OSD_W - 2, OSD_H - 2, zxColor(2, 1));
    VIDEO::vga.setFont(Font6x8);
    osdHome();
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(2, 1));
    VIDEO::vga.print(ERROR_TITLE);
    osdAt(2, 0);
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(0, 0));
    VIDEO::vga.println(errormsg.c_str());
    osdAt(osdMaxRows() - 1, 0);
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(2, 1));
    VIDEO::vga.print(ERROR_BOTTOM);
}

// Error panel and infinite loop
void OSD::errorHalt(string errormsg) {
    errorPanel(errormsg);
    while (1) {
        vTaskDelay(5 / portTICK_PERIOD_MS);
    }
}

// Centered message
void OSD::osdCenteredMsg(string msg, uint8_t warn_level) {
    osdCenteredMsg(msg,warn_level,1000);
}

void OSD::osdCenteredMsg(string msg, uint8_t warn_level, uint16_t millispause) {

    const unsigned short h = OSD_FONT_H * 3;
    const unsigned short y = scrAlignCenterY(h);
    unsigned short paper;
    unsigned short ink;
    unsigned int j;

    if (msg.length() > (scrW / 6) - 10) msg = msg.substr(0,(scrW / 6) - 10);

    const unsigned short w = (msg.length() + 2) * OSD_FONT_W;
    const unsigned short x = scrAlignCenterX(w);

    switch (warn_level) {
    case LEVEL_OK:
        ink = zxColor(7, 1);
        paper = zxColor(4, 0);
        break;
    case LEVEL_ERROR:
        ink = zxColor(7, 1);
        paper = zxColor(2, 0);
        break;
    case LEVEL_WARN:
        ink = zxColor(0, 0);
        paper = zxColor(6, 0);
        break;
    default:
        ink = zxColor(7, 0);
        paper = zxColor(1, 0);
    }

    if (millispause > 0) {
        // Save backbuffer data
        OSD::saveBackbufferData(x,y,w,h,true);
    }

    VIDEO::vga.fillRect(x, y, w, h, paper);
    // VIDEO::vga.rect(x - 1, y - 1, w + 2, h + 2, ink);
    VIDEO::vga.setTextColor(ink, paper);
    VIDEO::vga.setFont(Font6x8);
    VIDEO::vga.setCursor(x + OSD_FONT_W, y + OSD_FONT_H);
    VIDEO::vga.print(msg.c_str());

    if (millispause > 0) {

        vTaskDelay(millispause/portTICK_PERIOD_MS); // Pause if needed

        OSD::restoreBackbufferData(true);
    }
}

// Count NL chars inside a string, useful to count menu rows
unsigned short OSD::rowCount(string menu) {
    unsigned short count = 0;
    for (unsigned short i = 0; i < menu.length(); i++) {
        if (menu.at(i) == ASCII_NL) {
            count++;
        }
    }
    return count;
}

// Get a row text
string OSD::rowGet(string menu, unsigned short row) {
    unsigned short count = 0;
    unsigned short last = 0;
    for (unsigned short i = 0; i < menu.length(); i++) {
        if (menu.at(i) == ASCII_NL) {
            if (count == row) {
                return menu.substr(last,i - last);
            }
            count++;
            last = i + 1;
        }
    }
    return "<Unknown menu row>";
}

void OSD::HWInfo() {

    fabgl::VirtualKeyItem Nextkey;

    click();

    // Draw Hardware and memory info
    drawOSD(true);
    osdAt(2, 0);

    VIDEO::vga.setTextColor(zxColor(7, 0), zxColor(1, 0));

    // Get chip information
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);

    string textout = " ";
    textout += "Lilygo TTGO VGA32";
    textout += " H/W info\n";
    VIDEO::vga.print(textout.c_str());
    VIDEO::vga.print(" --------------------------------------\n");

    // string chipmodel[6]={"","ESP32","ESP32-S2","","ESP32-S3","ESP32-C3"};
    // string textout = " Chip model    : " + chipmodel[chip_info.model] + "\n";
    // VIDEO::vga.print(textout.c_str());

    // Chip models for ESP32
    textout = " Chip model    : ";
    uint32_t chip_ver = esp_efuse_get_pkg_ver();
    uint32_t pkg_ver = chip_ver & 0x7;
    switch (pkg_ver) {
        case EFUSE_RD_CHIP_VER_PKG_ESP32D0WDQ6 :
            if (chip_info.revision == 3)
                textout += "ESP32-D0WDQ6-V3";
            else
                textout += "ESP32-D0WDQ6";
            break;
        case EFUSE_RD_CHIP_VER_PKG_ESP32D0WDQ5 :
            if (chip_info.revision == 3)
                textout += "ESP32-D0WD-V3";
            else
                textout += "ESP32-D0WD";
            break;
        case EFUSE_RD_CHIP_VER_PKG_ESP32D2WDQ5 :
            textout += "ESP32-D2WD";
            break;
        case EFUSE_RD_CHIP_VER_PKG_ESP32PICOD2 :
            textout += "ESP32-PICO-D2";
            break;
        case EFUSE_RD_CHIP_VER_PKG_ESP32PICOD4 :
            textout += "ESP32-PICO-D4";
            break;
        case EFUSE_RD_CHIP_VER_PKG_ESP32PICOV302 :
            textout += "ESP32-PICO-V3-02";
            break;
        case EFUSE_RD_CHIP_VER_PKG_ESP32D0WDR2V3 :
            textout += "ESP32-D0WDR2-V3";
            break;
        default:
            textout += "Unknown";
    }
    textout += "\n";
    VIDEO::vga.print(textout.c_str());

    textout = " Chip cores    : " + to_string(chip_info.cores) + "\n";
    VIDEO::vga.print(textout.c_str());

    textout = " Chip revision : " + to_string(chip_info.revision) + "\n";
    VIDEO::vga.print(textout.c_str());

    uint32_t flash_bytes = 0;
    esp_flash_get_size(NULL, &flash_bytes);
    const uint32_t flash_mb = flash_bytes >> 20;
    textout = " Flash size    : " + to_string(flash_mb) + (chip_info.features & CHIP_FEATURE_EMB_FLASH ? "MB embedded" : "MB external") + "\n";
    VIDEO::vga.print(textout.c_str());

    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_SPIRAM);
    uint32_t psramsize = (info.total_free_bytes + info.total_allocated_bytes) >> 10;
    textout = " PSRAM size    : " + ( psramsize == 0 ? "N/A or disabled" : to_string(psramsize) + " MB") + "\n";
    VIDEO::vga.print(textout.c_str());

    textout = " IDF Version   : " + (string)(esp_get_idf_version()) + "\n";
    VIDEO::vga.print(textout.c_str());

    VIDEO::vga.print("\n Memory info\n");
    VIDEO::vga.print(" --------------------------------------\n");

    heap_caps_get_info(&info, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); // internal RAM, memory capable to store data or to create new task
    textout = " Total free bytes         : " + to_string(info.total_free_bytes) + "\n";
    VIDEO::vga.print(textout.c_str());

    textout = " Minimum free ever        : " + to_string(info.minimum_free_bytes) + "\n";
    VIDEO::vga.print(textout.c_str());

    textout = " Largest free block       : " + to_string(info.largest_free_block) + "\n";
    VIDEO::vga.print(textout.c_str());

    textout = " Free (MALLOC_CAP_32BIT)  : " + to_string(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT)) + "\n";
    VIDEO::vga.print(textout.c_str());

    UBaseType_t wm;
    wm = uxTaskGetStackHighWaterMark(NULL);
    textout = " Main  Task Stack HWM     : " + to_string(wm) + "\n";
    VIDEO::vga.print(textout.c_str());


    // wm = uxTaskGetStackHighWaterMark(loopTaskHandle);
    // printf("Loop Task Stack HWM: %u\n", wm);


    // Wait for key
    while (1) {



        if (QLemu::PS2Controller.keyboard()->virtualKeyAvailable()) {
            QLemu::PS2Controller.keyboard()->getNextVirtualKey(&Nextkey);
            if(!Nextkey.down) continue;
            if (Nextkey.vk == fabgl::VK_F1 || Nextkey.vk == fabgl::VK_ESCAPE || Nextkey.vk == fabgl::VK_RETURN || Nextkey.vk == fabgl::VK_JOY1A || Nextkey.vk == fabgl::VK_JOY1B || Nextkey.vk == fabgl::VK_JOY2A || Nextkey.vk == fabgl::VK_JOY2B) {
                click();
                break;
            }
        }

        vTaskDelay(5 / portTICK_PERIOD_MS);

    }


}

#define FWBUFFSIZE 512 /* 4096 */

void OSD::progressDialog(string title, string msg, int percent, int action) {

    static unsigned short h;
    static unsigned short y;
    static unsigned short w;
    static unsigned short x;
    static unsigned short progress_x;
    static unsigned short progress_y;
    static unsigned int j;

    bool curr_menu_saverect = menu_saverect;

    if (action == 0 ) { // SHOW

        h = (OSD_FONT_H * 6) + 2;
        y = scrAlignCenterY(h);

        if (msg.length() > (scrW / 6) - 4) msg = msg.substr(0,(scrW / 6) - 4);
        if (title.length() > (scrW / 6) - 4) title = title.substr(0,(scrW / 6) - 4);

        w = (((msg.length() > title.length() + 6 ? msg.length(): title.length() + 6) + 2) * OSD_FONT_W) + 2;
        x = scrAlignCenterX(w);

        // Save backbuffer data
        OSD::saveBackbufferData(x,y,w,h,true);

        // printf("SaveRectPos: %04X\n",SaveRectpos << 2);

        // Set font
        VIDEO::vga.setFont(Font6x8);

        // Menu border
        VIDEO::vga.rect(x, y, w, h, zxColor(0, 0));

        VIDEO::vga.fillRect(x + 1, y + 1, w - 2, OSD_FONT_H, zxColor(0,0));
        VIDEO::vga.fillRect(x + 1, y + 1 + OSD_FONT_H, w - 2, h - OSD_FONT_H - 2, zxColor(7,1));

        // Title
        VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(0, 0));
        VIDEO::vga.setCursor(x + OSD_FONT_W + 1, y + 1);
        VIDEO::vga.print(title.c_str());

        // Msg
        VIDEO::vga.setTextColor(zxColor(0, 0), zxColor(7, 1));
        VIDEO::vga.setCursor(scrAlignCenterX(msg.length() * OSD_FONT_W), y + 1 + (OSD_FONT_H * 2));
        VIDEO::vga.print(msg.c_str());

        // Rainbow
        unsigned short rb_y = y + 8;
        unsigned short rb_paint_x = x + w - 30;
        uint8_t rb_colors[] = {2, 6, 4, 5};
        for (uint8_t c = 0; c < 4; c++) {
            for (uint8_t i = 0; i < 5; i++) {
                VIDEO::vga.line(rb_paint_x + i, rb_y, rb_paint_x + 8 + i, rb_y - 8, zxColor(rb_colors[c], 1));
            }
            rb_paint_x += 5;
        }

        // Progress bar frame
        progress_x = scrAlignCenterX(72);
        progress_y = y + (OSD_FONT_H * 4);
        VIDEO::vga.rect(progress_x, progress_y, 72, OSD_FONT_H + 2, zxColor(0, 0));
        progress_x++;
        progress_y++;

    } else if (action == 1 ) { // UPDATE

        // Msg
        VIDEO::vga.setTextColor(zxColor(0, 0), zxColor(7, 1));
        VIDEO::vga.setCursor(scrAlignCenterX(msg.length() * OSD_FONT_W), y + 1 + (OSD_FONT_H * 2));
        VIDEO::vga.print(msg.c_str());

        // Progress bar
        int barsize = (70 * percent) / 100;
        VIDEO::vga.fillRect(progress_x, progress_y, barsize, OSD_FONT_H, zxColor(5,1));
        VIDEO::vga.fillRect(progress_x + barsize, progress_y, 70 - barsize, OSD_FONT_H, zxColor(7,1));

    } else if (action == 2) { // CLOSE

        // Restore backbuffer data
        OSD::restoreBackbufferData(true);
        menu_saverect = curr_menu_saverect;
    }
}

uint8_t OSD::msgDialog(string title, string msg, uint8_t type, const char *options, uint8_t default_opt) {

    const unsigned short h = (OSD_FONT_H * 6) + 2;
    const unsigned short y = scrAlignCenterY(h);

    if (msg.length() > (scrW / 6) - 4) msg = msg.substr(0,(scrW / 6) - 4);
    if (title.length() > (scrW / 6) - 4) title = title.substr(0,(scrW / 6) - 4);

    const unsigned short w = (((msg.length() > title.length() + 6 ? msg.length() : title.length() + 6) + 2) * OSD_FONT_W) + 2;
    const unsigned short x = scrAlignCenterX(w);

    // Save backbuffer data
    OSD::saveBackbufferData(x,y,w,h,true);

    // printf("SaveRectPos: %04X\n",SaveRectpos << 2);

    // Set font
    VIDEO::vga.setFont(Font6x8);

    // Menu border
    VIDEO::vga.rect(x, y, w, h, zxColor(0, 0));

    VIDEO::vga.fillRect(x + 1, y + 1, w - 2, OSD_FONT_H, zxColor(0,0));
    VIDEO::vga.fillRect(x + 1, y + 1 + OSD_FONT_H, w - 2, h - OSD_FONT_H - 2, zxColor(7,1));

    // Rainbow
    unsigned short rb_y = y + 8;
    unsigned short rb_paint_x = x + w - 30;
    uint8_t rb_colors[] = {2, 6, 4, 5};
    for (uint8_t c = 0; c < 4; c++) {
        for (uint8_t i = 0; i < 5; i++) {
            VIDEO::vga.line(rb_paint_x + i, rb_y, rb_paint_x + 8 + i, rb_y - 8, zxColor(rb_colors[c], 1));
        }
        rb_paint_x += 5;
    }

    // Title
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(0, 0));
    VIDEO::vga.setCursor(x + OSD_FONT_W + 1, y + 1);
    VIDEO::vga.print(title.c_str());

    // Msg
    VIDEO::vga.setTextColor(zxColor(0, 0), zxColor(7, 1));
    VIDEO::vga.setCursor(scrAlignCenterX(msg.length() * OSD_FONT_W), y + 1 + (OSD_FONT_H * 2));
    VIDEO::vga.print(msg.c_str());

    uint8_t res;

    switch (type) {
    case MSGDIALOG_CUSTOM:
        /* code */
        break;
    case MSGDIALOG_YESNO:
        options = OSD_MSGDIALOG_YESNO[Config::lang];
        default_opt = 2;
        break;
    }

    int num_opts = rowCount(options);
    int cur_opt = default_opt - 1;
    int w_opt = (w / num_opts);
    bool redraw = true;
    // printf("NumOpts: %d\n",num_opts);
    // printf("w: %d\n",w);
    // printf("w_opt: %d\n",w_opt);

    // // Ruler
    // VIDEO::vga.setTextColor(zxColor(0, 0), zxColor(7, 1));
    // VIDEO::vga.setCursor(x + 1, y + 1 + (OSD_FONT_H * 3));
    // VIDEO::vga.print("123456789012345678901234567");

    // Keyboard loop
    fabgl::VirtualKeyItem Menukey;
    while (1) {

        if (redraw) {
            int w_prn = x;
            int y_opt = y + 1 + (OSD_FONT_H * 4);
            for (int i = 0; i < num_opts; i++) {
                if (i == cur_opt)
                    VIDEO::vga.setTextColor(zxColor(0, 1), zxColor(5, 1));
                else
                    VIDEO::vga.setTextColor(zxColor(0, 0), zxColor(7, 1));
                string str_opt = rowGet(options, i);
                VIDEO::vga.setCursor(w_prn + ((w_opt - (str_opt.length() * OSD_FONT_W)) >> 1) , y_opt);
                VIDEO::vga.print(str_opt.c_str());
                w_prn += w_opt;
            }
            redraw = false;
        }


        // Process external keyboard
        if (QLemu::PS2Controller.keyboard()->virtualKeyAvailable()) {
            if (QLemu::readKbd(&Menukey)) {
                if (!Menukey.down) continue;
                if ((cur_opt > 0) && (Menukey.vk == fabgl::VK_LEFT || Menukey.vk == fabgl::VK_JOY1LEFT || Menukey.vk == fabgl::VK_JOY2LEFT)) {
                    cur_opt--;
                    redraw = true;
                    click();
                } else if ((cur_opt < num_opts - 1) && (Menukey.vk == fabgl::VK_RIGHT || Menukey.vk == fabgl::VK_JOY1RIGHT || Menukey.vk == fabgl::VK_JOY2RIGHT)) {
                    cur_opt++;
                    redraw = true;
                    click();
                } else if (Menukey.vk == fabgl::VK_RETURN || Menukey.vk == fabgl::VK_SPACE || Menukey.vk == fabgl::VK_JOY1B || Menukey.vk == fabgl::VK_JOY2B || Menukey.vk == fabgl::VK_JOY1C || Menukey.vk == fabgl::VK_JOY2C) {
                    res = cur_opt + 1;
                    break;
                } else if (Menukey.vk == fabgl::VK_ESCAPE || Menukey.vk == fabgl::VK_JOY1A || Menukey.vk == fabgl::VK_JOY2A) {
                    res = DLG_CANCEL;
                    break;
                }
            }

        }

        vTaskDelay(5 / portTICK_PERIOD_MS);

    }

    click();

    // Restore backbuffer data
    OSD::restoreBackbufferData(true);

    return res;

}

#define MENU_JOYSELKEY_EN "Key      \n"\
    "A-Z      \n"\
    "1-0      \n"\
    "Special  \n"\
    "PS/2     \n"
#define MENU_JOYSELKEY_ES_PT "Tecla    \n"\
    "A-Z      \n"\
    "1-0      \n"\
    "Especial \n"\
    "PS/2     \n"
static const char *MENU_JOYSELKEY[NLANGS] = { MENU_JOYSELKEY_EN, MENU_JOYSELKEY_ES_PT, MENU_JOYSELKEY_ES_PT };

#define MENU_JOY_AZ "A-Z\n"\
    "A\n"\
    "B\n"\
    "C\n"\
    "D\n"\
    "E\n"\
    "F\n"\
    "G\n"\
	"H\n"\
	"I\n"\
	"J\n"\
	"K\n"\
    "L\n"\
    "M\n"\
    "N\n"\
    "O\n"\
    "P\n"\
    "Q\n"\
    "R\n"\
	"S\n"\
	"T\n"\
	"U\n"\
	"V\n"\
    "W\n"\
    "X\n"\
    "Y\n"\
    "Z\n"

#define MENU_JOY_09 "0-9\n"\
	"0\n"\
    "1\n"\
    "2\n"\
    "3\n"\
    "4\n"\
    "5\n"\
    "6\n"\
    "7\n"\
    "8\n"\
    "9\n"

#define MENU_JOY_SPECIAL "Enter\n"\
    "Caps\n"\
    "SymbShift\n"\
    "Brk/Space\n"\
    "None\n"

#define MENU_JOY_PS2 "PS/2\n"\
    "F1\n"\
    "F2\n"\
    "F3\n"\
    "F4\n"\
    "F5\n"\
	"F6\n"\
	"F7\n"\
    "F8\n"\
    "F9\n"\
    "F10\n"\
    "F11\n"\
    "F12\n"\
    "Pause\n"\
    "PrtScr\n"\
    "Left\n"\
    "Right\n"\
    "Up\n"\
    "Down\n"

#define MENU_JOY_KEMPSTON "Kempston\n"\
    "Left\n"\
    "Right\n"\
    "Up\n"\
    "Down\n"\
    "Fire 1\n"\
    "Fire 2\n"

#define MENU_JOY_FULLER "Fuller\n"\
    "Left\n"\
    "Right\n"\
    "Up\n"\
    "Down\n"\
    "Fire\n"

string vkToText(int key) {

fabgl::VirtualKey vk = (fabgl::VirtualKey) key;

switch (vk)
{
case fabgl::VK_0:
    return "    0    ";
case fabgl::VK_1:
    return "    1    ";
case fabgl::VK_2:
    return "    2    ";
case fabgl::VK_3:
    return "    3    ";
case fabgl::VK_4:
    return "    4    ";
case fabgl::VK_5:
    return "    5    ";
case fabgl::VK_6:
    return "    6    ";
case fabgl::VK_7:
    return "    7    ";
case fabgl::VK_8:
    return "    8    ";
case fabgl::VK_9:
    return "    9    ";
case fabgl::VK_A:
    return "    A    ";
case fabgl::VK_B:
    return "    B    ";
case fabgl::VK_C:
    return "    C    ";
case fabgl::VK_D:
    return "    D    ";
case fabgl::VK_E:
    return "    E    ";
case fabgl::VK_F:
    return "    F    ";
case fabgl::VK_G:
    return "    G    ";
case fabgl::VK_H:
    return "    H    ";
case fabgl::VK_I:
    return "    I    ";
case fabgl::VK_J:
    return "    J    ";
case fabgl::VK_K:
    return "    K    ";
case fabgl::VK_L:
    return "    L    ";
case fabgl::VK_M:
    return "    M    ";
case fabgl::VK_N:
    return "    N    ";
case fabgl::VK_O:
    return "    O    ";
case fabgl::VK_P:
    return "    P    ";
case fabgl::VK_Q:
    return "    Q    ";
case fabgl::VK_R:
    return "    R    ";
case fabgl::VK_S:
    return "    S    ";
case fabgl::VK_T:
    return "    T    ";
case fabgl::VK_U:
    return "    U    ";
case fabgl::VK_V:
    return "    V    ";
case fabgl::VK_W:
    return "    W    ";
case fabgl::VK_X:
    return "    X    ";
case fabgl::VK_Y:
    return "    Y    ";
case fabgl::VK_Z:
    return "    Z    ";
case fabgl::VK_RETURN:
    return "  Enter  ";
case fabgl::VK_SPACE:
    return "Brk/Space";
case fabgl::VK_LSHIFT:
    return "  Caps   ";
case fabgl::VK_LCTRL:
    return "SymbShift";
case fabgl::VK_F1:
    return "   F1    ";
case fabgl::VK_F2:
    return "   F2    ";
case fabgl::VK_F3:
    return "   F3    ";
case fabgl::VK_F4:
    return "   F4    ";
case fabgl::VK_F5:
    return "   F5    ";
case fabgl::VK_F6:
    return "   F6    ";
case fabgl::VK_F7:
    return "   F7    ";
case fabgl::VK_F8:
    return "   F8    ";
case fabgl::VK_F9:
    return "   F9    ";
case fabgl::VK_F10:
    return "   F10   ";
case fabgl::VK_F11:
    return "   F11   ";
case fabgl::VK_F12:
    return "   F12   ";
case fabgl::VK_PAUSE:
    return "  Pause  ";
case fabgl::VK_PRINTSCREEN:
    return " PrtScr  ";
case fabgl::VK_LEFT:
    return "  Left   ";
case fabgl::VK_RIGHT:
    return "  Right  ";
case fabgl::VK_UP:
    return "   Up    ";
case fabgl::VK_DOWN:
    return "  Down   ";
case fabgl::VK_KEMPSTON_LEFT:
    return "Kmp.Left ";
case fabgl::VK_KEMPSTON_RIGHT:
    return "Kmp.Right";
case fabgl::VK_KEMPSTON_UP:
    return " Kmp.Up  ";
case fabgl::VK_KEMPSTON_DOWN:
    return "Kmp.Down ";
case fabgl::VK_KEMPSTON_FIRE:
    return "Kmp.Fire1";
case fabgl::VK_KEMPSTON_ALTFIRE:
    return "Kmp.Fire2";
case fabgl::VK_FULLER_LEFT:
    return "Fll.Left ";
case fabgl::VK_FULLER_RIGHT:
    return "Fll.Right";
case fabgl::VK_FULLER_UP:
    return " Fll.Up  ";
case fabgl::VK_FULLER_DOWN:
    return "Fll.Down ";
case fabgl::VK_FULLER_FIRE:
    return "Fll.Fire ";
default:
    return "  None   ";
}

}

unsigned int joyControl[12][3]={
    {34,55,zxColor(0,0)}, // Left
    {87,55,zxColor(0,0)}, // Right
    {63,30,zxColor(0,0)}, // Up
    {63,78,zxColor(0,0)}, // Down
    {49,109,zxColor(0,0)}, // Start
    {136,109,zxColor(0,0)}, // Mode
    {145,69,zxColor(0,0)}, // A
    {205,69,zxColor(0,0)}, // B
    {265,69,zxColor(0,0)}, // C
    {145,37,zxColor(0,0)}, // X
    {205,37,zxColor(0,0)}, // Y
    {265,37,zxColor(0,0)} // Z
};

void DrawjoyControls(unsigned short x, unsigned short y) {

    // Draw joy controls

    // Left arrow
    for (int i = 0; i <= 5; i++) {
        VIDEO::vga.line(x + joyControl[0][0] + i, y + joyControl[0][1] - i, x + joyControl[0][0] + i, y + joyControl[0][1] + i, joyControl[0][2]);
    }

    // Right arrow
    for (int i = 0; i <= 5; i++) {
        VIDEO::vga.line(x + joyControl[1][0] + i, y + joyControl[1][1] - ( 5 - i), x + joyControl[1][0] + i, y + joyControl[1][1] + ( 5 - i), joyControl[1][2]);
    }

    // Up arrow
    for (int i = 0; i <= 6; i++) {
        VIDEO::vga.line(x + joyControl[2][0] - i, y + joyControl[2][1] + i, x + joyControl[2][0] + i, y + joyControl[2][1] + i, joyControl[2][2]);
    }

    // Down arrow
    for (int i = 0; i <= 6; i++) {
        VIDEO::vga.line(x + joyControl[3][0] - (6 - i), y + joyControl[3][1] + i, x + joyControl[3][0] + ( 6 - i), y + joyControl[3][1] + i, joyControl[3][2]);
    }

    // START text
    VIDEO::vga.setTextColor(joyControl[4][2], zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[4][0], y + joyControl[4][1]);
    VIDEO::vga.print("START");

    // MODE text
    VIDEO::vga.setTextColor(joyControl[5][2], zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[5][0], y + joyControl[5][1]);
    VIDEO::vga.print("MODE");

    // Text A
    VIDEO::vga.setTextColor( joyControl[6][2],zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[6][0], y + joyControl[6][1]);
    VIDEO::vga.circle(x + joyControl[6][0] + 3, y + joyControl[6][1] + 3, 6,  joyControl[6][2]);
    VIDEO::vga.print("A");

    // Text B
    VIDEO::vga.setTextColor(joyControl[7][2],zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[7][0], y + joyControl[7][1]);
    VIDEO::vga.circle(x + joyControl[7][0] + 3, y + joyControl[7][1] + 3, 6,  joyControl[7][2]);
    VIDEO::vga.print("B");

    // Text C
    VIDEO::vga.setTextColor(joyControl[8][2],zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[8][0], y + joyControl[8][1]);
    VIDEO::vga.circle(x + joyControl[8][0] + 3, y + joyControl[8][1] + 3, 6, joyControl[8][2]);
    VIDEO::vga.print("C");

    // Text X
    VIDEO::vga.setTextColor(joyControl[9][2],zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[9][0], y + joyControl[9][1]);
    VIDEO::vga.circle(x + joyControl[9][0] + 3, y + joyControl[9][1] + 3, 6, joyControl[9][2]);
    VIDEO::vga.print("X");

    // Text Y
    VIDEO::vga.setTextColor(joyControl[10][2],zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[10][0], y + joyControl[10][1]);
    VIDEO::vga.circle(x + joyControl[10][0] + 3, y + joyControl[10][1] + 3, 6, joyControl[10][2]);
    VIDEO::vga.print("Y");

    // Text Z
    VIDEO::vga.setTextColor(joyControl[11][2],zxColor(7, 1));
    VIDEO::vga.setCursor(x + joyControl[11][0], y + joyControl[11][1]);
    VIDEO::vga.circle(x + joyControl[11][0] + 3, y + joyControl[11][1] + 3, 6, joyControl[11][2]);
    VIDEO::vga.print("Z");

}

string OSD::input(int x, int y, string inputLabel, string text, int inputSize, int maxSize, uint16_t ink_color, uint16_t paper_color, bool fat32mode) {

    fabgl::VirtualKeyItem Nextkey;
    const string fat32forbidden="\\/:*?\"<>|\x7F"; // Characters not valid for FAT32 filenames
    uint8_t CursorFlash = 0;
    string inputValue = text;
    bool mode_E = false;
    int cursor_pos = inputValue.size();
    size_t pos_begin = 0;
    int displayLimit = maxSize > inputSize ? inputSize : maxSize;

    // Set font
    VIDEO::vga.setFont(Font6x8);

    while (1) {



        while (QLemu::PS2Controller.keyboard()->virtualKeyAvailable()) {

            QLemu::PS2Controller.keyboard()->getNextVirtualKey(&Nextkey);

            if(!Nextkey.down) continue;

            if (Nextkey.vk == fabgl::VK_LEFT) {
                if (cursor_pos > 0) cursor_pos--;
                click();
                continue;
            } else
            if (Nextkey.vk == fabgl::VK_RIGHT) {
                if (cursor_pos < inputValue.size()) cursor_pos++;
                click();
                continue;
            } else
            if (Nextkey.vk == fabgl::VK_HOME) {
                cursor_pos = 0;
                click();
                continue;
            } else
            if (Nextkey.vk == fabgl::VK_END) {
                cursor_pos = inputValue.size();
                click();
                continue;
            } else
            if (Nextkey.vk == fabgl::VK_BACKSPACE) {
                if (cursor_pos > 0) {
                    inputValue = inputValue.substr(0,cursor_pos - 1) + inputValue.substr(cursor_pos);
                    cursor_pos--;
                }
                click();
            } else
            if (Nextkey.vk == fabgl::VK_DELETE) {
                if (cursor_pos < inputValue.size()) {
                    inputValue = inputValue.substr(0,cursor_pos) + inputValue.substr(cursor_pos + 1);
                }
                click();
            } else
            if (Nextkey.vk == fabgl::VK_RETURN) {
                click();
                QLemu::PS2Controller.keyboard()->injectVirtualKey(fabgl::VK_LCTRL, false, false);
                QLemu::PS2Controller.keyboard()->injectVirtualKey(fabgl::VK_LSHIFT, false, false);
                return inputValue;
            } else
            if (Nextkey.vk == fabgl::VK_ESCAPE) {
                click();
                QLemu::PS2Controller.keyboard()->injectVirtualKey(fabgl::VK_LCTRL, false, false);
                QLemu::PS2Controller.keyboard()->injectVirtualKey(fabgl::VK_LSHIFT, false, false);
                return "";
            } else {

                int ascii = 0;

                if ( ( QLemu::PS2Controller.keyboard()->isVKDown(fabgl::VK_LCTRL) || QLemu::PS2Controller.keyboard()->isVKDown(fabgl::VK_RCTRL) ) &&
                    ( QLemu::PS2Controller.keyboard()->isVKDown(fabgl::VK_LSHIFT) || QLemu::PS2Controller.keyboard()->isVKDown(fabgl::VK_RSHIFT) )
                ) {
                    mode_E = !mode_E;
                }

                if ( QLemu::PS2Controller.keyboard()->isVKDown(fabgl::VK_LCTRL) || QLemu::PS2Controller.keyboard()->isVKDown(fabgl::VK_RCTRL) ) {
                    if ( !mode_E ) {
                        switch (Nextkey.vk) {

                            case fabgl::VK_1        : ascii = '!'; break; /**< Exclamation mark: ! */
                            case fabgl::VK_2        : ascii = '@'; break; /**< At: @ */
                            case fabgl::VK_3        : ascii = '#'; break; /**< Hash: # */
                            case fabgl::VK_4        : ascii = '$'; break; /**< Dollar: $ */
                            case fabgl::VK_5        : ascii = '%'; break; /**< Percent: % */
                            case fabgl::VK_6        : ascii = '&'; break; /**< Ampersand: & */
                            case fabgl::VK_7        : ascii = '\''; break; /**< Quote: ' */
                            case fabgl::VK_8        : ascii = '('; break; /**< Left parenthesis: ( */
                            case fabgl::VK_9        : ascii = ')'; break; /**< Right parenthesis: ) */
                            case fabgl::VK_0        : ascii = '_'; break; /**< Underscore: _ */

                            case fabgl::VK_r        :
                            case fabgl::VK_R        : ascii = '<'; break; /**< Less: < */

                            case fabgl::VK_t        :
                            case fabgl::VK_T        : ascii = '>'; break; /**< Greater: > */

                            case fabgl::VK_o        :
                            case fabgl::VK_O        : ascii = ';'; break; /**< Semicolon: ; */

                            case fabgl::VK_p        :
                            case fabgl::VK_P        : ascii = '"'; break; /**< Double quote: " */

                            case fabgl::VK_h        :
                            case fabgl::VK_H        : ascii = '^'; break; /**< ↑ > */

                            case fabgl::VK_j        :
                            case fabgl::VK_J        : ascii = '-'; break; /**< Minus: - */

                            case fabgl::VK_k        :
                            case fabgl::VK_K        : ascii = '+'; break; /**< Plus: + */

                            case fabgl::VK_l        :
                            case fabgl::VK_L        : ascii = '='; break; /**< Equals: = */

                            case fabgl::VK_z        :
                            case fabgl::VK_Z        : ascii = ':'; break; /**< Colon: : */

                            case fabgl::VK_x        :
                            case fabgl::VK_X        : ascii = '`'; break; /**< Pound: £ */

                            case fabgl::VK_c        :
                            case fabgl::VK_C        : ascii = '?'; break; /**< Question mark: ? */

                            case fabgl::VK_v        :
                            case fabgl::VK_V        : ascii = '/'; break; /**< Slash: / */

                            case fabgl::VK_b        :
                            case fabgl::VK_B        : ascii = '*'; break; /**< Asterisk: * */

                            case fabgl::VK_n        :
                            case fabgl::VK_N        : ascii = ','; break; /**< Comma: , */

                            case fabgl::VK_m        :
                            case fabgl::VK_M        : ascii = '.'; break; /**< Period: . */

                        }

                    } else {
                        switch (Nextkey.vk) {
                            case fabgl::VK_a        :
                            case fabgl::VK_A        : ascii = '~'; break; /**< Tilde: ~ */

                            case fabgl::VK_s        :
                            case fabgl::VK_S        : ascii = '|'; break; /**< Vertical bar: | */

                            case fabgl::VK_d        :
                            case fabgl::VK_D        : ascii = '\\'; break; /**< Backslash: \ */

                            case fabgl::VK_f        :
                            case fabgl::VK_F        : ascii = '{'; break; /**< Left brace: { */

                            case fabgl::VK_g        :
                            case fabgl::VK_G        : ascii = '}'; break; /**< Right brace: } */

                            case fabgl::VK_y        :
                            case fabgl::VK_Y        : ascii = '['; break; /**< Left bracket: [ */

                            case fabgl::VK_u        :
                            case fabgl::VK_U        : ascii = ']'; break; /**< Right bracket: ] */

                            case fabgl::VK_p        :
                            case fabgl::VK_P        : ascii = 0x7f; break; /**< copyright symbol > */

                        }
                    }
                } else {

                    if (Nextkey.vk >= fabgl::VK_0 && Nextkey.vk <= fabgl::VK_9)
                        ascii = Nextkey.vk + 46;
                    else if (Nextkey.vk >= fabgl::VK_a && Nextkey.vk <= fabgl::VK_z)
                        ascii = Nextkey.vk + 75;
                    else if (Nextkey.vk >= fabgl::VK_A && Nextkey.vk <= fabgl::VK_Z)
                        ascii = Nextkey.vk + 17;
                    else if (Nextkey.vk == fabgl::VK_PERIOD)
                        ascii = '.';
                    else if (Nextkey.vk == fabgl::VK_COMMA)
                        ascii = ',';
                    else if (Nextkey.vk == fabgl::VK_SEMICOLON)
                        ascii = ';';
                    else if (Nextkey.vk == fabgl::VK_QUOTE)
                        ascii = '"';

                }

                if ( !ascii && Nextkey.vk == fabgl::VK_SPACE ) {
                    ascii = ASCII_SPC;
                }

                if ( ascii && inputValue.length() < maxSize ) {

                    if (!fat32mode || (fat32forbidden.find(ascii) == std::string::npos)) {
                        inputValue = inputValue.substr(0,cursor_pos) + char(ascii) + inputValue.substr(cursor_pos);
                        cursor_pos++;
                        mode_E = false;
                        click();
                    } else {
                        OSD::osdCenteredMsg(OSD_FAT32_INVALIDCHAR[Config::lang], LEVEL_WARN, 500);
                    }

                }

            }

        }

        if ((++CursorFlash & 0xF) == 0) {

            if (cursor_pos < pos_begin)
                pos_begin = cursor_pos;
            else if (cursor_pos - pos_begin >= displayLimit)
                pos_begin = cursor_pos - displayLimit;

            std::string visibleText = inputValue.substr(pos_begin, displayLimit);

            menuAt(y, x);
            VIDEO::vga.setTextColor(ink_color, paper_color);
            VIDEO::vga.print(inputLabel.c_str());

            size_t relativeCursorPos = cursor_pos - pos_begin;
            if (relativeCursorPos > 0)
                VIDEO::vga.print(visibleText.substr(0, relativeCursorPos).c_str());

            if (CursorFlash > 63) {
                VIDEO::vga.setTextColor(paper_color, ink_color);
                if (CursorFlash == 128) CursorFlash = 0;
            }
            VIDEO::vga.print(mode_E ? "E" : "L");

            VIDEO::vga.setTextColor(ink_color, paper_color);

            if (relativeCursorPos < visibleText.size())
                VIDEO::vga.print(visibleText.substr(relativeCursorPos).c_str());

            if (visibleText.size() < displayLimit)
                VIDEO::vga.print(std::string(displayLimit - visibleText.size(), ' ').c_str());

        }

        vTaskDelay(5 / portTICK_PERIOD_MS);

    }

    return "";

}

// ===========================================================================
// ESP32-QL: the QL's menus and keys
// ===========================================================================

static string mdv_label(int drive)
{
    const string n = QLemu::mdvName(drive);
    return n == "" ? OSD_NONE[Config::lang] : n;
}

// A file from the SD card (the file dialog of its type): its full path, "" if none
// (the folder is remembered: path is FileUtils' and cfgpath Config's copy)
static string pickFile(uint8_t ftype, string &path, string &cfgpath, const char *title, const char *cfgkey)
{
    if (!FileUtils::isSDReady()) {
        OSD::osdCenteredMsg(OSD_NOSD[Config::lang], LEVEL_WARN, 1500);
        return "";
    }
    // the dialog's answer: "R" + name (Enter) or "S" + name (Shift+Enter), "" if none
    string f = OSD::fileDialog(path, title, ftype, 50, 18, FILEDIALOG_RENAME | FILEDIALOG_DELETE | FILEDIALOG_MKDIR);
    cfgpath = path;
    Config::save(cfgkey);
    if (f.size() < 2 || (f[0] != 'R' && f[0] != 'S')) return "";
    return FileUtils::MountPoint + path + f.substr(1);
}

static void restartAsk()
{
    if (OSD::msgDialog(OSD_RESTART[Config::lang], OSD_RESTART_NOW[Config::lang], MSGDIALOG_YESNO) == DLG_YES) OSD::esp_hard_reset();
}

// A check-box menu (title + items "text\t[tag]"): the tag chosen, "" if none
static string checkMenu(const char *menu, const string &cur)
{
    string m = menu;
    OSD::menu_curopt = OSD::prepare_checkbox_menu(m, cur);
    if (!OSD::menu_curopt) OSD::menu_curopt = 1;
    const unsigned short opt = OSD::menuRun(m);
    if (!opt) return "";
    // the tag of row opt
    string row = OSD::rowGet(menu, opt);
    size_t a = row.find('['), b = row.find(']');
    return a == string::npos || b == string::npos ? "" : row.substr(a + 1, b - a - 1);
}

static void menuMicrodrives()
{
    OSD::menu_curopt = 1;
    for (;;) {
        OSD::menu_level = 1;
        OSD::menu_saverect = true;
        string m = string(MENU_MDV_TITLE[Config::lang]) + "mdv1_  " + mdv_label(0) + "\t>\n" + "mdv2_  " + mdv_label(1) + "\t>\n";
        const unsigned short d = OSD::menuRun(m);
        if (!d) return;
        const int drive = d - 1;
        OSD::menu_level = 2;
        OSD::menu_saverect = true;
        OSD::menu_curopt = 1;
        const unsigned short a = OSD::menuRun(drive ? MENU_MDV_ACT2[Config::lang] : MENU_MDV_ACT1[Config::lang]);
        const bool eject = drive ? a == 2 : a == 3;
        if (a && !eject) {
            const string file = pickFile(DISK_MDVFILE, FileUtils::MDV_Path, Config::MDV_Path, MENU_MDV_SEL[Config::lang], "MDV_Path");
            if (file != "") {
                const bool boot = drive == 0 && a == 2;
                if (QLemu::insertMDV(drive, file, boot)) {
                    (drive ? Config::mdv2 : Config::mdv1) = file;
                    Config::save(drive ? "mdv2" : "mdv1");
                    OSD::osdCenteredMsg(OSD_MDV_IN[Config::lang], LEVEL_INFO, 1000);
                    return;
                }
                OSD::osdCenteredMsg(OSD_MDV_BAD[Config::lang], LEVEL_WARN, 2000);
            }
        } else if (eject) {
            QLemu::ejectMDV(drive);
            OSD::osdCenteredMsg(OSD_MDV_OUT[Config::lang], LEVEL_INFO, 1000);
            return;
        }
        OSD::menu_curopt = d;
    }
}

static bool menuDisk()
{
    OSD::menu_level = 1;
    OSD::menu_saverect = true;
    OSD::menu_curopt = 1;
    string m = MENU_DISK[Config::lang];
    if (QLemu::diskName() != "") m.replace(m.find('\n'), 1, "  [" + QLemu::diskName() + "]\n");
    const unsigned short a = OSD::menuRun(m);
    if (a == 1) {
        const string file = pickFile(DISK_DSKFILE, FileUtils::DSK_Path, Config::DSK_Path, MENU_DSK_SEL[Config::lang], "DSK_Path");
        if (file == "") return false;
        if (QLemu::mountDisk(file)) {
            OSD::osdCenteredMsg(OSD_DSK_IN[Config::lang], LEVEL_INFO, 1000);
            return true;
        }
        OSD::osdCenteredMsg(OSD_DSK_BAD[Config::lang], LEVEL_WARN, 2000);
    } else if (a == 2) {
        QLemu::ejectDisk();
        OSD::osdCenteredMsg(OSD_DSK_OUT[Config::lang], LEVEL_INFO, 1000);
        return true;
    }
    return false;
}

static bool menuMachine()
{
    OSD::menu_curopt = 1;
    for (;;) {
        OSD::menu_level = 1;
        OSD::menu_saverect = true;
        const unsigned short o = OSD::menuRun(MENU_MACHINE[Config::lang]);
        if (!o) return false;
        OSD::menu_level = 2;
        OSD::menu_saverect = true;
        if (o == 1) {
            const string t = checkMenu(MENU_RAM[Config::lang], to_string(Config::ram));
            if (t != "" && atoi(t.c_str()) != Config::ram) {
                Config::ram = atoi(t.c_str());
                Config::save("ram");
                QLemu::reset();
                return true;
            }
        } else if (o == 2) {
            const string t = checkMenu(MENU_ROM[Config::lang], Config::romFile == "Auto" ? "A" : "F");
            string want = "";
            if (t == "A") want = "Auto";
            else if (t == "F") {
                OSD::menu_level = 3;
                const string file = pickFile(DISK_ROMFILE, FileUtils::ROM_Path, Config::ROM_Path, MENU_ROM_SEL[Config::lang], "ROM_Path");
                if (file != "") want = file;
            }
            if (want != "") {
                const string old = Config::romFile;
                Config::romFile = want;
                if (QLemu::reloadROMs()) {
                    Config::save("romFile");
                    QLemu::reset();
                    OSD::osdCenteredMsg(OSD_ROM_OK[Config::lang], LEVEL_INFO, 1000);
                    return true;
                }
                OSD::osdCenteredMsg(QLroms::error(), LEVEL_WARN, 2500);
                Config::romFile = old;
                QLemu::reloadROMs();
            }
        } else if (o == 3) {
            const string t = checkMenu(MENU_BOOT[Config::lang], to_string(Config::boot));
            if (t != "") { Config::boot = atoi(t.c_str()); Config::save("boot"); }
        } else if (o == 4) {
            const string t = checkMenu((string(MENU_AUTOBOOT_TITLE[Config::lang]) + MENU_YESNO[Config::lang]).c_str(), Config::autoboot ? "Y" : "N");
            if (t != "") { Config::autoboot = t == "Y"; Config::save("autoboot"); }
        }
        OSD::menu_curopt = o;
    }
}

static void menuOptions()
{
    OSD::menu_curopt = 1;
    for (;;) {
        OSD::menu_level = 1;
        OSD::menu_saverect = true;
        const unsigned short o = OSD::menuRun(MENU_OPTIONS[Config::lang]);
        if (!o) return;
        OSD::menu_level = 2;
        OSD::menu_saverect = true;
        string t;
        switch (o) {
        case 1:
            t = checkMenu(MENU_LANG[Config::lang], to_string(Config::lang));
            if (t != "") {
                Config::lang = atoi(t.c_str());
                Config::save("language");
                VIDEO::vga.setCodepage(LANGCODEPAGE[Config::lang]);
                return;                     // (the menus again in the new language: F12)
            }
            break;
        case 2:
            t = checkMenu(MENU_VOLUME[Config::lang], to_string(QLemu::aud_volume & ~3));
            if (t != "") {
                QLemu::setVolume(atoi(t.c_str()));
                Config::volume = QLemu::aud_volume;
                Config::save("volume");
            }
            break;
        case 3:
            t = checkMenu(MENU_PS2PORT[Config::lang], to_string(Config::ps2_port));
            if (t != "" && atoi(t.c_str()) != Config::ps2_port) {
                Config::ps2_port = atoi(t.c_str());
                Config::save("ps2_port");
                restartAsk();
            }
            break;
        case 4:
            t = checkMenu((string(MENU_SCANLINES_TITLE[Config::lang]) + MENU_YESNO[Config::lang]).c_str(), Config::scanlines ? "Y" : "N");
            if (t != "" && (t == "Y") != Config::scanlines) {
                Config::scanlines = t == "Y";
                Config::save("scanlines");
                restartAsk();
            }
            break;
        case 5: {
            OSD::menu_curopt = 1;
            const unsigned short c = OSD::menuRun(MENU_CENTER[Config::lang]);
            if (c) {
                if (c == 1) Config::CenterH -= 4;
                else if (c == 2) Config::CenterH += 4;
                else if (c == 3) Config::CenterV -= 1;
                else if (c == 4) Config::CenterV += 1;
                else Config::CenterH = Config::CenterV = 0;
                if (Config::CenterH > 40) Config::CenterH = 40;
                if (Config::CenterH < -40) Config::CenterH = -40;
                if (Config::CenterV > 2) Config::CenterV = 2;
                if (Config::CenterV < -2) Config::CenterV = -2;
                Config::save("CenterH");
                Config::save("CenterV");
                restartAsk();
            }
            break;
        }
        case 6:
            t = checkMenu((string(MENU_STATS_TITLE[Config::lang]) + MENU_YESNO[Config::lang]).c_str(), Config::ShowStats ? "Y" : "N");
            if (t != "") { Config::ShowStats = t == "Y"; Config::save("ShowStats"); }
            break;
        }
        OSD::menu_curopt = o;
    }
}

static bool menuReset()
{
    OSD::menu_level = 1;
    OSD::menu_saverect = true;
    OSD::menu_curopt = 1;
    const unsigned short o = OSD::menuRun(MENU_RESET[Config::lang]);
    if (o == 1) {
        QLemu::reset();
        return true;
    } else if (o == 2) {
        QLemu::ejectMDV(0);
        QLemu::ejectMDV(1);
        QLemu::ejectDisk();
        QLemu::reset();
        return true;
    } else if (o == 3) {
        OSD::esp_hard_reset();
    }
    return false;
}

static void volumeBar()
{
    // the volume as a bar at the bottom (ESPectrum's), gone after a second
    const int w = 16 * 6 + 2, x = OSD::scrAlignCenterX(w + 60), y = OSD::scrH - 20;
    VIDEO::vga.fillRect(x, y, w + 60, 12, zxColor(1, 0));
    VIDEO::vga.rect(x, y, w + 60, 12, zxColor(7, 0));
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    VIDEO::vga.setCursor(x + 4, y + 2);
    VIDEO::vga.print(OSD_VOLUME[Config::lang]);
    VIDEO::vga.fillRect(x + 56, y + 3, w, 6, zxColor(0, 0));
    VIDEO::vga.fillRect(x + 57, y + 4, QLemu::aud_volume * 6, 4, zxColor(4, 1));
    vTaskDelay(600 / portTICK_PERIOD_MS);
}

void OSD::do_OSD(fabgl::VirtualKey KeytoESP, bool CTRL, bool SHIFT) {

    VIDEO::OSD = 1;

    if (KeytoESP == fabgl::VK_F12 && CTRL) {
        esp_hard_reset();
    } else if (KeytoESP == fabgl::VK_F12) {

        // the main menu
        menu_curopt = 1;
        for (bool done = false; !done;) {
            menu_saverect = false;
            menu_level = 0;
            string title = "ESP32-QL " + string(Config::ram == QL_RAM_128K ? "128K" : Config::ram == QL_RAM_640K ? "640K" : "896K") + "\n";
            const unsigned short opt = menuRun(title + MENU_MAIN[Config::lang]);
            switch (opt) {
            case 0: done = true; break;
            case 1: menuMicrodrives(); done = true; break;
            case 2: done = menuDisk(); break;
            case 3: done = menuMachine(); break;
            case 4: menuOptions(); break;
            case 5: done = menuReset(); break;
            case 6: helpDlg(); break;
            case 7: AboutDlg(); break;
            }
            if (!done) menu_curopt = opt;
        }

    } else if (KeytoESP == fabgl::VK_F6 || KeytoESP == fabgl::VK_F7) {

        const int drive = KeytoESP == fabgl::VK_F7;
        menu_level = 0;
        menu_saverect = false;
        const string file = pickFile(DISK_MDVFILE, FileUtils::MDV_Path, Config::MDV_Path, MENU_MDV_SEL[Config::lang], "MDV_Path");
        if (file != "") {
            if (QLemu::insertMDV(drive, file, false)) {
                (drive ? Config::mdv2 : Config::mdv1) = file;
                Config::save(drive ? "mdv2" : "mdv1");
                osdCenteredMsg(OSD_MDV_IN[Config::lang], LEVEL_INFO, 800);
            } else osdCenteredMsg(OSD_MDV_BAD[Config::lang], LEVEL_WARN, 2000);
        }

    } else if (KeytoESP == fabgl::VK_F8) {

        menu_level = 0;
        menu_saverect = false;
        const string file = pickFile(DISK_DSKFILE, FileUtils::DSK_Path, Config::DSK_Path, MENU_DSK_SEL[Config::lang], "DSK_Path");
        if (file != "") {
            if (QLemu::mountDisk(file)) osdCenteredMsg(OSD_DSK_IN[Config::lang], LEVEL_INFO, 800);
            else osdCenteredMsg(OSD_DSK_BAD[Config::lang], LEVEL_WARN, 2000);
        }

    } else if (KeytoESP == fabgl::VK_F9 || KeytoESP == fabgl::VK_F10) {

        int v = QLemu::aud_volume + (KeytoESP == fabgl::VK_F10 ? 1 : -1);
        if (v < 0) v = 0;
        QLemu::setVolume(v);
        Config::volume = QLemu::aud_volume;
        Config::save("volume");
        volumeBar();

    } else if (KeytoESP == fabgl::VK_F11) {

        QLemu::reset();
        osdCenteredMsg(OSD_RESET_DONE[Config::lang], LEVEL_INFO, 500);

    } else if (KeytoESP == fabgl::VK_PRINTSCREEN) {

        VIDEO::OSD = 0;
        CaptureToBmp();
        osdCenteredMsg(OSD_SCREENSHOT[Config::lang], LEVEL_INFO, 800);

    } else if (KeytoESP == fabgl::VK_PAUSE) {

        // paused until a key
        osdCenteredMsg(OSD_PAUSE[Config::lang], LEVEL_INFO, 0);
        fabgl::VirtualKeyItem k;
        for (;;) {
            if (QLemu::readKbd(&k) && k.down) break;
            vTaskDelay(20 / portTICK_PERIOD_MS);
        }

    }

    // the QL's picture again where the OSD drew
    VIDEO::OSD = 0;
    VIDEO::full_redraw = true;

}

void OSD::helpDlg() {

    // (the OSD's window, as About's: blue, its title bar; the help's title under it)
    drawOSD(false);
    osdAt(2, 0);
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    VIDEO::vga.print((string(" ") + OSD_HELP_TITLE[Config::lang] + "\n\n").c_str());
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    VIDEO::vga.print(OSD_HELP[Config::lang]);
    fabgl::VirtualKeyItem k;
    for (;;) {
        if (QLemu::readKbd(&k) && k.down) break;
        vTaskDelay(20 / portTICK_PERIOD_MS);
    }
    click();

}

void OSD::AboutDlg() {

    VIDEO::OSD = 1;
    drawOSD(true);
    osdAt(2, 0);
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    VIDEO::vga.print(
        " ESP32-QL " EMU_VERSION "\n"
#if defined(QL_RP2350)
        " A Sinclair QL emulator: the ESP32's, on the RP2350-PiZero\n\n"
#elif defined(QL_PC)
        " A Sinclair QL emulator: the ESP32's, on the PC (SDL2)\n\n"
#else
        " A Sinclair QL emulator for the ESP32 (TTGO VGA32)\n\n"
#endif
        " The QL's hardware (68008, 8049 IPC, ZX8301, ZX8302,\n"
        " microdrives, WIN / FLP devices) from cMESYS\n"
        "   github.com/Chusogar/cMESYS\n\n"
        " Its architecture, GUI and components from ESPectrum\n"
        "   (c) 2023-2025 Victor Iborra [Eremus], David Crespo\n"
        "   github.com/EremusOne/ESPectrum\n\n"
        " FabGL (PS/2) (c) Fabrizio Di Vittorio\n"
        " ESP32Lib (VGA) (c) bitluni, CC BY-SA 4.0\n"
        " Musashi 68000 core (c) Karl Stenerud\n"
        " pwm_audio (c) Espressif, Apache 2.0\n"
        " miniz (c) Rich Geldreich, MIT\n"
#if defined(QL_RP2350)
        " PicoDVI (c) Luke Wren, BSD; Pico-PIO-USB (c) sekigon, MIT\n"
        " TinyUSB (c) Ha Thach, MIT; FatFs (c) ChaN\n"
#elif defined(QL_PC)
        " SDL2 (c) Sam Lantinga, zlib\n"
#endif
        "\n"
        " GNU General Public License v3 or later\n\n"
        " Any key: back\n");
    fabgl::VirtualKeyItem k;
    const int64_t until = esp_timer_get_time() + 30000000;
    while (esp_timer_get_time() < until) {
        if (QLemu::readKbd(&k) && k.down) break;
        vTaskDelay(20 / portTICK_PERIOD_MS);
    }
    click();
    VIDEO::OSD = 0;
    VIDEO::full_redraw = true;

}

void OSD::romsMissing() {

    // (the OSD's window, as Help's: the message has several lines, which a
    // message box's one line cut)
    VIDEO::OSD = 1;
    drawOSD(false);
    osdAt(2, 0);
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    string text = string(" ") + OSD_ROMS_MISSING_TITLE[Config::lang] + "\n\n";
    string msg = OSD_ROMS_MISSING[Config::lang];
    for (size_t a = 0; a < msg.size();) {
        const size_t b = msg.find('\n', a);
        text += " " + msg.substr(a, b == string::npos ? string::npos : b - a) + "\n";
        if (b == string::npos) break;
        a = b + 1;
    }
    text += "\n " + QLroms::error() + "\n\n " + OSD_ANYKEY[Config::lang] + "\n";
    VIDEO::vga.print(text.c_str());
    fabgl::VirtualKeyItem k;
    for (;;) {
        if (QLemu::readKbd(&k) && k.down) break;
        vTaskDelay(20 / portTICK_PERIOD_MS);
    }
    click();
    VIDEO::OSD = 0;
    VIDEO::full_redraw = true;

}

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

#include <stdio.h>
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "ESPConfig.h"

uint8_t Config::ram = QL_RAM_896K;
string Config::romFile = "Auto";
uint8_t Config::boot = QL_BOOT_F1;
bool Config::autoboot = true;

string Config::mdv1 = NO_FILE;
string Config::mdv2 = NO_FILE;
string Config::win = NO_FILE;
string Config::flp = NO_FILE;

uint8_t Config::lang = 0;
uint8_t Config::volume = 12;
uint8_t Config::ps2_port = PS2_PORT_AUTO;
bool Config::scanlines = false;
int8_t Config::CenterH = 0;
int8_t Config::CenterV = 0;
bool Config::StartMsg = true;
bool Config::slog_on = true;
bool Config::ShowStats = false;

string Config::MDV_Path = "/";
string Config::DSK_Path = "/";
string Config::ROM_Path = "/";
uint16_t Config::MDV_begin_row = 1, Config::MDV_focus = 1;
uint16_t Config::DSK_begin_row = 1, Config::DSK_focus = 1;
uint16_t Config::ROM_begin_row = 1, Config::ROM_focus = 1;
uint8_t Config::MDV_fdMode = 0, Config::DSK_fdMode = 0, Config::ROM_fdMode = 0;
string Config::MDV_fileSearch = "", Config::DSK_fileSearch = "", Config::ROM_fileSearch = "";

uint8_t Config::esp32rev = 0;
uint32_t Config::psram_size = 0;

enum ConfigType { CONFIG_TYPE_STRING, CONFIG_TYPE_BOOL, CONFIG_TYPE_UINT8, CONFIG_TYPE_UINT16, CONFIG_TYPE_INT8 };

struct ConfigEntry {
    const char *key;
    ConfigType type;
    void *value;
};

// The saved settings (NVS keys: at most 15 characters)
static const ConfigEntry configEntries[] = {
    {"ram", CONFIG_TYPE_UINT8, &Config::ram},
    {"romFile", CONFIG_TYPE_STRING, &Config::romFile},
    {"boot", CONFIG_TYPE_UINT8, &Config::boot},
    {"autoboot", CONFIG_TYPE_BOOL, &Config::autoboot},
    {"mdv1", CONFIG_TYPE_STRING, &Config::mdv1},
    {"mdv2", CONFIG_TYPE_STRING, &Config::mdv2},
    {"win", CONFIG_TYPE_STRING, &Config::win},
    {"flp", CONFIG_TYPE_STRING, &Config::flp},
    {"language", CONFIG_TYPE_UINT8, &Config::lang},
    {"volume", CONFIG_TYPE_UINT8, &Config::volume},
    {"ps2_port", CONFIG_TYPE_UINT8, &Config::ps2_port},
    {"scanlines", CONFIG_TYPE_BOOL, &Config::scanlines},
    {"CenterH", CONFIG_TYPE_INT8, &Config::CenterH},
    {"CenterV", CONFIG_TYPE_INT8, &Config::CenterV},
    {"StartMsg", CONFIG_TYPE_BOOL, &Config::StartMsg},
    {"slog", CONFIG_TYPE_BOOL, &Config::slog_on},
    {"ShowStats", CONFIG_TYPE_BOOL, &Config::ShowStats},
    {"MDV_Path", CONFIG_TYPE_STRING, &Config::MDV_Path},
    {"DSK_Path", CONFIG_TYPE_STRING, &Config::DSK_Path},
    {"ROM_Path", CONFIG_TYPE_STRING, &Config::ROM_Path},
    {"MDV_begin_row", CONFIG_TYPE_UINT16, &Config::MDV_begin_row},
    {"MDV_focus", CONFIG_TYPE_UINT16, &Config::MDV_focus},
    {"DSK_begin_row", CONFIG_TYPE_UINT16, &Config::DSK_begin_row},
    {"DSK_focus", CONFIG_TYPE_UINT16, &Config::DSK_focus},
    {"ROM_begin_row", CONFIG_TYPE_UINT16, &Config::ROM_begin_row},
    {"ROM_focus", CONFIG_TYPE_UINT16, &Config::ROM_focus},
    {"MDV_fdMode", CONFIG_TYPE_UINT8, &Config::MDV_fdMode},
    {"DSK_fdMode", CONFIG_TYPE_UINT8, &Config::DSK_fdMode},
    {"ROM_fdMode", CONFIG_TYPE_UINT8, &Config::ROM_fdMode},
    {"MDV_fileSearch", CONFIG_TYPE_STRING, &Config::MDV_fileSearch},
    {"DSK_fileSearch", CONFIG_TYPE_STRING, &Config::DSK_fileSearch},
    {"ROM_fileSearch", CONFIG_TYPE_STRING, &Config::ROM_fileSearch},
};

static bool nvs_ready(void)
{
    static bool done;
    if (done) return true;
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    done = err == ESP_OK;
    return done;
}

void Config::load() {

    if (!nvs_ready()) return;

    nvs_handle_t handle;
    if (nvs_open("storage", NVS_READONLY, &handle) != ESP_OK) return;   // (nothing saved yet: the defaults)

    for (const auto &entry : configEntries) {
        switch (entry.type) {
            case CONFIG_TYPE_STRING: {
                size_t len = 0;
                if (nvs_get_str(handle, entry.key, NULL, &len) == ESP_OK && len) {
                    char *buf = (char *)malloc(len);
                    if (buf && nvs_get_str(handle, entry.key, buf, &len) == ESP_OK) *static_cast<string *>(entry.value) = buf;
                    free(buf);
                }
                break;
            }
            case CONFIG_TYPE_BOOL: {
                char buf[8];
                size_t len = sizeof buf;
                if (nvs_get_str(handle, entry.key, buf, &len) == ESP_OK) *static_cast<bool *>(entry.value) = strcmp(buf, "true") == 0;
                break;
            }
            case CONFIG_TYPE_UINT8:
                nvs_get_u8(handle, entry.key, static_cast<uint8_t *>(entry.value));
                break;
            case CONFIG_TYPE_UINT16:
                nvs_get_u16(handle, entry.key, static_cast<uint16_t *>(entry.value));
                break;
            case CONFIG_TYPE_INT8:
                nvs_get_i8(handle, entry.key, static_cast<int8_t *>(entry.value));
                break;
        }
    }

    nvs_close(handle);

    if (lang > 2) lang = 0;
    if (ram > QL_RAM_896K) ram = QL_RAM_896K;
    if (boot > QL_BOOT_NONE) boot = QL_BOOT_F1;
    if (ps2_port > PS2_PORT_2) ps2_port = PS2_PORT_AUTO;
    if (volume > 16) volume = 12;

}

void Config::save() { save("all"); }

void Config::save(string value) {

    if (!nvs_ready()) return;

    nvs_handle_t handle;
    if (nvs_open("storage", NVS_READWRITE, &handle) != ESP_OK) return;

    for (const auto &entry : configEntries) {
        if (value != "all" && value != entry.key) continue;
        switch (entry.type) {
            case CONFIG_TYPE_STRING: nvs_set_str(handle, entry.key, static_cast<string *>(entry.value)->c_str()); break;
            case CONFIG_TYPE_BOOL: nvs_set_str(handle, entry.key, *static_cast<bool *>(entry.value) ? "true" : "false"); break;
            case CONFIG_TYPE_UINT8: nvs_set_u8(handle, entry.key, *static_cast<uint8_t *>(entry.value)); break;
            case CONFIG_TYPE_UINT16: nvs_set_u16(handle, entry.key, *static_cast<uint16_t *>(entry.value)); break;
            case CONFIG_TYPE_INT8: nvs_set_i8(handle, entry.key, *static_cast<int8_t *>(entry.value)); break;
        }
    }

    nvs_commit(handle);
    nvs_close(handle);

}

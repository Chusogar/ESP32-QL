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
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_chip_info.h"
#include "esp_rom_sys.h"
#include "esp_memory_utils.h"
#include "pwm_audio.h"

#include "QLemu.h"
#include <algorithm>
#include "QLroms.h"
#include "ESPConfig.h"
#include "FileUtils.h"
#include "OSDMain.h"
#include "Video.h"
#include "CaptureBMP.h"
#include "messages.h"
#include "hardpins.h"

extern "C" {
#include "ql_core.h"
#include "ql_windev.h"
#include "ql_cart_host.h"
#include "rom_data.h"
#include "ql_mdv.h"
}

fabgl::PS2Controller QLemu::PS2Controller;
bool QLemu::ps2kbd = false;
uint8_t QLemu::ps2_port_used = 0;
uint8_t QLemu::aud_volume = 12;
bool QLemu::romsOK = false;
bool QLemu::paused = false;
int64_t QLemu::elapsed = 0, QLemu::idle = 0;
uint32_t QLemu::frames = 0;
float QLemu::fps = 0, QLemu::cpu_pct = 0;

static uint8_t *ram_blocks[QL_RAM_BLOCKS];
static uint8_t *xram;                       // the expansion (PSRAM): up to 768 KB
static uint8_t *mdv_buf[2];                 // the microdrives' images (QLAY .mdv, PSRAM)
#ifdef QL_MDV_ON_DEMAND
static FILE *mdv_file[2];                   // (or their files, read a sector at a time)
static int mdv_read_sector(void *user, unsigned sector, uint8_t dest[QL_MDV_SECTOR_BYTES]);
#endif
static string mdv_name[2] = {"", ""};
static FILE *disk_file;                     // the WIN / FLP image, read as used
static string disk_name = "";

// ---------------------------------------------------------------------------
// Audio: the QL's samples (22050 Hz, 16-bit) as 8-bit PWM on GPIO 25
// ---------------------------------------------------------------------------
static QueueHandle_t audioQueue;
#define AUDIO_MAX QL_AUDIO_MAX
static uint8_t audioBuf[2][AUDIO_MAX];
struct AudioJob { uint8_t *buf; int n; };

void QLemu::audioTask(void *unused) {

    pwm_audio_config_t pac = {};
    pac.duty_resolution    = LEDC_TIMER_8_BIT;
    pac.gpio_num_left      = SPEAKER_PIN;
    pac.ledc_channel_left  = LEDC_CHANNEL_0;
    pac.gpio_num_right     = -1;
    pac.ledc_channel_right = LEDC_CHANNEL_1;
    pac.ledc_timer_sel     = LEDC_TIMER_0;
    pac.ringbuf_len        = 3072;
    pwm_audio_init(&pac);
    pwm_audio_set_param(QL_AUDIO_RATE, LEDC_TIMER_8_BIT, 1);
    pwm_audio_start();
    pwm_audio_set_volume((int8_t)aud_volume - ESP_VOLUME_MAX);

    AudioJob job;
    for (;;) {
        if (xQueueReceive(audioQueue, &job, portMAX_DELAY) != pdTRUE) continue;
        size_t written;
        pwm_audio_write(job.buf, job.n, &written, 20 / portTICK_PERIOD_MS);
    }

}

void QLemu::setVolume(uint8_t vol) {

    if (vol > ESP_VOLUME_MAX) vol = ESP_VOLUME_MAX;
    aud_volume = vol;
    pwm_audio_set_volume((int8_t)vol - ESP_VOLUME_MAX);

}

// ---------------------------------------------------------------------------
// Memory / start-up
// ---------------------------------------------------------------------------
void QLemu::showMemInfo(const char *caption) {

    if (!Config::slog_on) return;
    printf("* %s: internal %u (largest %u), PSRAM %u\n", caption,
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

}

static void ps2_start() {

    // the keyboard on the port Config says, or (Auto) the one that answers
    const uint8_t want = Config::ps2_port;
    if (want != PS2_PORT_2) {
        QLemu::PS2Controller.begin(PS2Preset::KeyboardPort0, KbdMode::CreateVirtualKeysQueue);
        QLemu::ps2kbd = QLemu::PS2Controller.keyboard()->isKeyboardAvailable();
        QLemu::ps2_port_used = QLemu::ps2kbd ? 1 : 0;
        if (QLemu::ps2kbd || want == PS2_PORT_1) return;
        QLemu::PS2Controller.end();
    }
    QLemu::PS2Controller.begin(PS2Preset::KeyboardPort1, KbdMode::CreateVirtualKeysQueue);
    QLemu::ps2kbd = QLemu::PS2Controller.keyboard()->isKeyboardAvailable();
    QLemu::ps2_port_used = QLemu::ps2kbd ? 2 : 0;

}

void QLemu::applyRAM() {

    static const uint32_t xbytes[] = {0, 512 * 1024, QL_XRAM_896K};
    uint32_t n = xram ? xbytes[Config::ram] : 0;
    ql_set_ram_expansion(xram, n);

}

bool QLemu::reloadROMs() {

    romsOK = QLroms::load(Config::romFile);
    if (romsOK) printf("ROMs: %s\n", QLroms::name.c_str());
    else printf("ROMs: %s\n", QLroms::error().c_str());
    return romsOK;

}

void QLemu::setup() {

    Config::load();

    // the file dialogs' last folders (as ESPectrum's start-up)
    auto restore_dir = [](string &path, const string &saved, uint8_t ftype) {
        path = saved.size() && saved[0] == '/' && saved.back() == '/' ? saved : "/";
        const int lev = path != "/" ? (int)count(path.begin(), path.end(), '/') - 1 : 0;
        FileUtils::fileTypes[ftype].dirLevel = lev;
        for (int i = 0; i <= lev; i++) FileUtils::fileTypes[ftype].begin_row[i] = FileUtils::fileTypes[ftype].focus[i] = 2;
    };
    restore_dir(FileUtils::MDV_Path, Config::MDV_Path, DISK_MDVFILE);
    restore_dir(FileUtils::DSK_Path, Config::DSK_Path, DISK_DSKFILE);
    restore_dir(FileUtils::ROM_Path, Config::ROM_Path, DISK_ROMFILE);

    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    Config::esp32rev = chip_info.revision / 100;   // (ESP-IDF 5: major * 100 + minor)
    Config::psram_size = heap_caps_get_total_size(MALLOC_CAP_SPIRAM) >> 10;
    aud_volume = Config::volume;

    if (Config::slog_on) {
        printf("\nESP32-QL %s: ESP32 rev. %u, PSRAM %u KB\n", EMU_VERSION, (unsigned)Config::esp32rev, (unsigned)Config::psram_size);
        showMemInfo("start");
    }

    // The QL's RAM: 4 x 32 KB (internal RAM when there is room: the busiest
    // first, $28000 the system variables, $20000 the screen), the expansion
    // in the PSRAM
    static const int order[QL_RAM_BLOCKS] = {1, 0, 2, 3};
    for (int k = 0; k < QL_RAM_BLOCKS; k++) {
        const int i = order[k];
        ram_blocks[i] = (uint8_t *)heap_caps_calloc(1, 0x8000, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!ram_blocks[i]) ram_blocks[i] = (uint8_t *)heap_caps_calloc(1, 0x8000, MALLOC_CAP_8BIT);
    }
    xram = (uint8_t *)heap_caps_calloc(1, QL_XRAM_896K, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!xram) Config::ram = QL_RAM_128K;       // (no PSRAM: 128 KB, whatever was saved)

    // The video first (its framebuffer wants 128 KB of internal RAM)
    VIDEO::Init();
    showMemInfo("VGA");
    VIDEO::BootStep("ESP32-QL %s  ESP32 rev %u, PSRAM %u KB, internal %u KB free", EMU_VERSION, (unsigned)Config::esp32rev, (unsigned)Config::psram_size,
                    (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10));
    VIDEO::BootStep("QL RAM: %s", ram_blocks[0] && ram_blocks[1] && ram_blocks[2] && ram_blocks[3] ? (xram ? "128K + 768K" : "128K") : "NOT ALLOCATED");

    VIDEO::BootStep("SD card...");
    FileUtils::initFileSystem();
    showMemInfo("SD card");
    VIDEO::BootStep("SD card: %s", FileUtils::SDReady ? "mounted" : "none");

    VIDEO::BootStep("PS/2...");
    ps2_start();
    VIDEO::BootStep("PS/2 keyboard: %s", ps2kbd ? (ps2_port_used == 1 ? "port 1 (keyboard connector)" : "port 2 (mouse connector)") : "none");

    VIDEO::BootStep("Audio...");
#ifdef QL_NO_TASKS
    // (no tasks: the frame loop writes the samples itself)
    pwm_audio_config_t pac = {};
    pac.ringbuf_len = 3072;
    pwm_audio_init(&pac);
    pwm_audio_set_param(QL_AUDIO_RATE, LEDC_TIMER_8_BIT, 1);
    pwm_audio_start();
    pwm_audio_set_volume((int8_t)aud_volume - ESP_VOLUME_MAX);
#else
    audioQueue = xQueueCreate(2, sizeof(AudioJob));
    xTaskCreatePinnedToCore(&QLemu::audioTask, "audioTask", 3072, NULL, configMAX_PRIORITIES - 1, NULL, 1);
#endif

    VIDEO::BootStep("ROMs...");
    reloadROMs();
    VIDEO::BootStep("ROMs: %s", romsOK ? QLroms::name.c_str() : QLroms::error().c_str());
#ifdef QL_DIAG
    Config::ShowStats = true;
    VIDEO::BootStep("Starting the QL (diagnostic build: stats on, 5 s pause)");
    vTaskDelay(5000 / portTICK_PERIOD_MS);
#endif
    reset();
    VIDEO::BootStep("QL started");

    if (Config::StartMsg) {
        OSD::AboutDlg();
        Config::StartMsg = false;
        Config::save("StartMsg");
    }
    if (!romsOK) OSD::romsMissing();

    showMemInfo("ready");

}

void QLemu::reset() {

    if (!romsOK) return;
    ql_init(ql_rom, ql_ipc_rom, ram_blocks, 0);
    applyRAM();
    ql_windev_install();                // win1_ / flp1_ from disk images
    ql_reset();

    // the media of the last session
#ifdef QL_MDV_ON_DEMAND
    for (int d = 0; d < 2; d++) {
        const string &cfg = d ? Config::mdv2 : Config::mdv1;
        if (mdv_file[d]) ql_cart_insert_reader(d, mdv_read_sector, mdv_file[d]);
        else if (cfg != NO_FILE) insertMDV(d, cfg, false);
    }
#else
    if (Config::mdv1 != NO_FILE && !mdv_buf[0]) insertMDV(0, Config::mdv1, false);
    else if (mdv_buf[0]) ql_cart_insert(0, mdv_buf[0]);
    if (Config::mdv2 != NO_FILE && !mdv_buf[1]) insertMDV(1, Config::mdv2, false);
    else if (mdv_buf[1]) ql_cart_insert(1, mdv_buf[1]);
#endif
    if (!disk_file) {
        if (Config::win != NO_FILE) mountDisk(Config::win);
        else if (Config::flp != NO_FILE) mountDisk(Config::flp);
    }

    // QDOS's "F1 monitor / F2 TV" prompt: ql_autoboot presses F1 until the
    // BOOT is opened (with a medium to boot from); F2 or nothing otherwise
    if (Config::boot == QL_BOOT_F1 && Config::autoboot) ql_autoboot();
    VIDEO::Reset();
    releaseKeys();

}

// ---------------------------------------------------------------------------
// Media
// ---------------------------------------------------------------------------
static string base_name(const string &p) { size_t s = p.find_last_of('/'); return s == string::npos ? p : p.substr(s + 1); }

#ifdef QL_MDV_ON_DEMAND
// The cartridge read from its file a sector at a time (no room for its
// 171 KB image): what the QL writes stays in memory, as with an image
static int mdv_read_sector(void *user, unsigned sector, uint8_t dest[QL_MDV_SECTOR_BYTES])
{
    FILE *f = (FILE *)user;
    if (!f || fseek(f, (long)sector * QL_MDV_SECTOR_BYTES, SEEK_SET) != 0) return -1;
    return fread(dest, 1, QL_MDV_SECTOR_BYTES, f) == QL_MDV_SECTOR_BYTES ? 0 : -1;
}

bool QLemu::insertMDV(int drive, const string &path, bool boot) {

    if (drive < 0 || drive > 1) return false;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0 || ftell(f) < QL_MDV_IMAGE_BYTES) { fclose(f); return false; }
    ql_cart_insert(drive, NULL);
    if (mdv_file[drive]) fclose(mdv_file[drive]);
    mdv_file[drive] = f;
    mdv_name[drive] = base_name(path);
    if (drive == 0 && boot) ql_mount_reader(mdv_read_sector, f);
    else ql_cart_insert_reader(drive, mdv_read_sector, f);
    return true;

}
#else
bool QLemu::insertMDV(int drive, const string &path, bool boot) {

    if (drive < 0 || drive > 1) return false;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    if (!mdv_buf[drive]) mdv_buf[drive] = (uint8_t *)heap_caps_malloc(QL_MDV_IMAGE_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!mdv_buf[drive]) mdv_buf[drive] = (uint8_t *)malloc(QL_MDV_IMAGE_BYTES);
    bool ok = mdv_buf[drive] && fread(mdv_buf[drive], 1, QL_MDV_IMAGE_BYTES, f) == QL_MDV_IMAGE_BYTES;
    fclose(f);
    if (!ok) return false;
    mdv_name[drive] = base_name(path);
    if (drive == 0 && boot) ql_mount(mdv_buf[0]);      // (reset, F1, mdv1_boot)
    else ql_cart_insert(drive, mdv_buf[drive]);
    return true;

}
#endif

void QLemu::ejectMDV(int drive) {

    if (drive < 0 || drive > 1) return;
    ql_cart_insert(drive, NULL);
#ifdef QL_MDV_ON_DEMAND
    if (mdv_file[drive]) fclose(mdv_file[drive]);
    mdv_file[drive] = NULL;
#endif
    mdv_name[drive] = "";
    (drive ? Config::mdv2 : Config::mdv1) = NO_FILE;
    Config::save(drive ? "mdv2" : "mdv1");

}

static int disk_read(void *user, uint32_t off, void *dst, uint32_t len)
{
    FILE *f = (FILE *)user;
    if (!f || fseek(f, off, SEEK_SET)) return -1;
    return (int)fread(dst, 1, len, f);
}

bool QLemu::mountDisk(const string &path) {

    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    uint8_t head[8] = {0};
    fread(head, 1, sizeof head, f);
    fseek(f, 0, SEEK_END);
    const uint32_t size = (uint32_t)ftell(f);
    bool ok = false;
    const string name = base_name(path);
    FILE *old = disk_file;
    if (ql_windev_is(head, sizeof head)) {
        ok = ql_cart_host_load_win(disk_read, f, size, name.c_str());
        if (ok) { Config::win = path; Config::flp = NO_FILE; }
    } else if (ql_flp_is(head, sizeof head)) {
        ok = ql_cart_host_load_flp(disk_read, f, size, name.c_str());
        if (ok) { Config::flp = path; Config::win = NO_FILE; }
    }
    if (!ok) { fclose(f); return false; }
    disk_file = f;
    disk_name = name;
    if (old) fclose(old);
    Config::save("win");
    Config::save("flp");
    return true;

}

void QLemu::ejectDisk() {

    ql_windev_unmount();
    ql_flp_unmount(1);
    if (disk_file) fclose(disk_file);
    disk_file = NULL;
    disk_name = "";
    Config::win = Config::flp = NO_FILE;
    Config::save("win");
    Config::save("flp");

}

string QLemu::mdvName(int drive) { return drive >= 0 && drive <= 1 ? mdv_name[drive] : ""; }
string QLemu::diskName() { return disk_name; }

// ---------------------------------------------------------------------------
// Keyboard: the PC's keys as the QL's at the same places (the US layout's
// virtual keys, shifted or not, are the key's place); Backspace and Delete as
// the QL's CTRL + LEFT / RIGHT
// ---------------------------------------------------------------------------
struct KeyMap { fabgl::VirtualKey vk; int8_t k1, k2; };
#define K(vk, k) {fabgl::vk, (int8_t)(k), -1}
#define K2(vk, a, b) {fabgl::vk, (int8_t)(a), (int8_t)(b)}
static const KeyMap keymap[] = {
    K(VK_a, QLK_A), K(VK_A, QLK_A), K(VK_b, QLK_B), K(VK_B, QLK_B), K(VK_c, QLK_C), K(VK_C, QLK_C),
    K(VK_d, QLK_D), K(VK_D, QLK_D), K(VK_e, QLK_E), K(VK_E, QLK_E), K(VK_f, QLK_F), K(VK_F, QLK_F),
    K(VK_g, QLK_G), K(VK_G, QLK_G), K(VK_h, QLK_H), K(VK_H, QLK_H), K(VK_i, QLK_I), K(VK_I, QLK_I),
    K(VK_j, QLK_J), K(VK_J, QLK_J), K(VK_k, QLK_K), K(VK_K, QLK_K), K(VK_l, QLK_L), K(VK_L, QLK_L),
    K(VK_m, QLK_M), K(VK_M, QLK_M), K(VK_n, QLK_N), K(VK_N, QLK_N), K(VK_o, QLK_O), K(VK_O, QLK_O),
    K(VK_p, QLK_P), K(VK_P, QLK_P), K(VK_q, QLK_Q), K(VK_Q, QLK_Q), K(VK_r, QLK_R), K(VK_R, QLK_R),
    K(VK_s, QLK_S), K(VK_S, QLK_S), K(VK_t, QLK_T), K(VK_T, QLK_T), K(VK_u, QLK_U), K(VK_U, QLK_U),
    K(VK_v, QLK_V), K(VK_V, QLK_V), K(VK_w, QLK_W), K(VK_W, QLK_W), K(VK_x, QLK_X), K(VK_X, QLK_X),
    K(VK_y, QLK_Y), K(VK_Y, QLK_Y), K(VK_z, QLK_Z), K(VK_Z, QLK_Z),
    K(VK_1, QLK_1), K(VK_EXCLAIM, QLK_1), K(VK_2, QLK_2), K(VK_AT, QLK_2), K(VK_3, QLK_3), K(VK_HASH, QLK_3),
    K(VK_4, QLK_4), K(VK_DOLLAR, QLK_4), K(VK_5, QLK_5), K(VK_PERCENT, QLK_5), K(VK_6, QLK_6), K(VK_CARET, QLK_6),
    K(VK_7, QLK_7), K(VK_AMPERSAND, QLK_7), K(VK_8, QLK_8), K(VK_ASTERISK, QLK_8), K(VK_9, QLK_9),
    K(VK_LEFTPAREN, QLK_9), K(VK_0, QLK_0), K(VK_RIGHTPAREN, QLK_0),
    K(VK_KP_0, QLK_0), K(VK_KP_1, QLK_1), K(VK_KP_2, QLK_2), K(VK_KP_3, QLK_3), K(VK_KP_4, QLK_4),
    K(VK_KP_5, QLK_5), K(VK_KP_6, QLK_6), K(VK_KP_7, QLK_7), K(VK_KP_8, QLK_8), K(VK_KP_9, QLK_9),
    K(VK_MINUS, QLK_MINUS), K(VK_UNDERSCORE, QLK_MINUS), K(VK_KP_MINUS, QLK_MINUS),
    K(VK_EQUALS, QLK_EQUALS), K(VK_PLUS, QLK_EQUALS),
    K2(VK_KP_PLUS, QLK_SHIFT, QLK_EQUALS), K2(VK_KP_MULTIPLY, QLK_SHIFT, QLK_8), K(VK_KP_DIVIDE, QLK_SLASH),
    K(VK_KP_PERIOD, QLK_PERIOD),
    K(VK_GRAVEACCENT, QLK_POUND), K(VK_TILDE, QLK_POUND), K(VK_POUND, QLK_POUND),
    K(VK_BACKSLASH, QLK_BACKSLASH), K(VK_VERTICALBAR, QLK_BACKSLASH),
    K(VK_LEFTBRACKET, QLK_LBRACKET), K(VK_LEFTBRACE, QLK_LBRACKET),
    K(VK_RIGHTBRACKET, QLK_RBRACKET), K(VK_RIGHTBRACE, QLK_RBRACKET),
    K(VK_SEMICOLON, QLK_SEMICOLON), K(VK_COLON, QLK_SEMICOLON),
    K(VK_QUOTE, QLK_QUOTE), K(VK_QUOTEDBL, QLK_QUOTE),
    K(VK_COMMA, QLK_COMMA), K(VK_LESS, QLK_COMMA), K(VK_PERIOD, QLK_PERIOD), K(VK_GREATER, QLK_PERIOD),
    K(VK_SLASH, QLK_SLASH), K(VK_QUESTION, QLK_SLASH),
    K(VK_SPACE, QLK_SPACE), K(VK_RETURN, QLK_ENTER), K(VK_KP_ENTER, QLK_ENTER), K(VK_ESCAPE, QLK_ESC),
    K(VK_TAB, QLK_TAB), K(VK_CAPSLOCK, QLK_CAPS),
    K(VK_LSHIFT, QLK_SHIFT), K(VK_RSHIFT, QLK_SHIFT), K(VK_LCTRL, QLK_CTRL), K(VK_RCTRL, QLK_CTRL),
    K(VK_LALT, QLK_ALT), K(VK_RALT, QLK_ALT),
    K(VK_UP, QLK_UP), K(VK_DOWN, QLK_DOWN), K(VK_LEFT, QLK_LEFT), K(VK_RIGHT, QLK_RIGHT),
    K(VK_KP_UP, QLK_UP), K(VK_KP_DOWN, QLK_DOWN), K(VK_KP_LEFT, QLK_LEFT), K(VK_KP_RIGHT, QLK_RIGHT),
    K2(VK_BACKSPACE, QLK_CTRL, QLK_LEFT), K2(VK_DELETE, QLK_CTRL, QLK_RIGHT), K2(VK_KP_DELETE, QLK_CTRL, QLK_RIGHT),
    K2(VK_HOME, QLK_ALT, QLK_LEFT), K2(VK_END, QLK_ALT, QLK_RIGHT),
    K2(VK_PAGEUP, QLK_SHIFT, QLK_UP), K2(VK_PAGEDOWN, QLK_SHIFT, QLK_DOWN),
    K(VK_F1, QLK_F1), K(VK_F2, QLK_F2), K(VK_F3, QLK_F3), K(VK_F4, QLK_F4), K(VK_F5, QLK_F5),
};
#undef K
#undef K2

// how many PC keys hold each QL key down (a QL key shared by two PC keys)
static uint8_t held[64];

static void ql_hold(int k, bool down)
{
    if (k < 0) return;
    if (down) {
        if (held[k]++ == 0) ql_key(k, true);
    } else if (held[k]) {
        if (--held[k] == 0) ql_key(k, false);
    }
}

void QLemu::releaseKeys() {

    memset(held, 0, sizeof held);
    ql_keys_clear();

}

bool QLemu::readKbd(fabgl::VirtualKeyItem *Nextkey) {

    if (!ps2kbd) return false;
    return PS2Controller.keyboard()->getNextVirtualKey(Nextkey, 0);

}

void QLemu::processKeyboard() {

    if (!ps2kbd) return;
    auto Kbd = PS2Controller.keyboard();
    fabgl::VirtualKeyItem k;
    while (Kbd->virtualKeyAvailable()) {
        if (!readKbd(&k)) break;
        // the emulator's keys: F6-F12, Print Screen, Pause (not the QL's)
        if (k.down) {
            switch (k.vk) {
            case fabgl::VK_F6: case fabgl::VK_F7: case fabgl::VK_F8: case fabgl::VK_F9: case fabgl::VK_F10:
            case fabgl::VK_F11: case fabgl::VK_F12: case fabgl::VK_PRINTSCREEN: case fabgl::VK_PAUSE:
                releaseKeys();
                OSD::do_OSD(k.vk, k.CTRL, k.SHIFT);
                releaseKeys();
                continue;
            default:
                break;
            }
        }
        for (const auto &m : keymap) {
            if (m.vk != k.vk) continue;
            ql_hold(m.k1, k.down);
            ql_hold(m.k2, k.down);
            break;
        }
    }

}

// ---------------------------------------------------------------------------
// The frame loop: the QL's frame, its sound, its picture, at 50.08 Hz (the
// audio's buffer the clock, as ESPectrum's standard VGA modes)
// ---------------------------------------------------------------------------
void QLemu::loop() {

    int64_t stat_t = esp_timer_get_time(), stat_busy = 0;
    uint32_t stat_frames = 0;
    int64_t next = esp_timer_get_time() + QL_FRAME_US;
    int buf = 0;

    for (;;) {

        const int64_t t0 = esp_timer_get_time();

        processKeyboard();

        if (romsOK && !paused) {
            const int16_t *audio;
            const int n = ql_run_frame(&audio);
            uint8_t *a = audioBuf[buf];
            buf ^= 1;
            const int m = n < AUDIO_MAX ? n : AUDIO_MAX;
            for (int i = 0; i < m; i++) {
                int v = 128 + audio[i] / 32;
                a[i] = v < 0 ? 0 : v > 255 ? 255 : v;
            }
#ifdef QL_NO_TASKS
            size_t written;
            pwm_audio_write(a, m, &written, 0);
#else
            AudioJob job = {a, m};
            xQueueSend(audioQueue, &job, 0);
#endif
            VIDEO::Render(false);
#ifdef QL_DIAG
            if (frames < 3 || frames % 250 == 0) printf("frame %u\n", (unsigned)frames);
#endif
            frames++;
            stat_frames++;
        }

        elapsed = esp_timer_get_time() - t0;
        stat_busy += elapsed;

        // the stats, once a second
        const int64_t now = esp_timer_get_time();
        if (now - stat_t >= 1000000) {
            fps = stat_frames * 1e6f / (now - stat_t);
            cpu_pct = 100.0f * stat_busy / (now - stat_t);
            if (Config::ShowStats && !VIDEO::OSD) {
                char line[40];
                snprintf(line, sizeof line, " CPU %3.0f%%  FPS %5.2f ", cpu_pct, fps);
                VIDEO::DrawStats(line);
            }
            if (Config::slog_on && (frames % 500) < 50) printf("QL: %.2f fps, CPU %.0f%%\n", fps, cpu_pct);
            stat_t = now;
            stat_busy = 0;
            stat_frames = 0;
        }

        // the frame's time: the audio's ring buffer kept half full
        const uint32_t queued = pwm_audio_rbstats();       // (bytes in the ring)
        int64_t adjust = ((int64_t)queued - 1536) / 2;     // (samples over / under half: 45 us each)
        if (adjust > 2000) adjust = 2000;
        if (adjust < -2000) adjust = -2000;
        next += QL_FRAME_US + adjust;
        idle = next - esp_timer_get_time();
        if (idle > 2000) vTaskDelay((idle - 1000) / 1000 / portTICK_PERIOD_MS);
        while (esp_timer_get_time() < next) {}
        if (esp_timer_get_time() - next > 4 * QL_FRAME_US) next = esp_timer_get_time();   // (far behind: start again)

    }

}

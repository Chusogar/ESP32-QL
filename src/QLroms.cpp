/*

ESP32-QL, a Sinclair QL emulator for Espressif ESP32 SoC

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
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <vector>
#include "esp_heap_caps.h"
#include "QLroms.h"
#include "FileUtils.h"
#include "ESPConfig.h"
#include "miniz/miniz.h"

extern "C" {
#include "rom_data.h"
}

// rom_data.h's: the ROMs from the SD card, no cartridge in the firmware
const uint8_t *ql_rom = NULL;
const uint8_t *ql_ipc_rom = NULL;
const uint8_t *const ql_mdv_image = NULL;
const char ql_mdv_name[] = "";

string QLroms::err;
string QLroms::name;

#define K48 0xc000
#define K2  0x0800

// ---------------------------------------------------------------------------
// A .zip's entries (the central directory; stored or deflated)
// ---------------------------------------------------------------------------
struct ZipEntry {
    string name;
    uint32_t crc, csize, usize, lofs;
    uint16_t method;
};

static uint16_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }

static bool zip_list(FILE *f, vector<ZipEntry> &out)
{
    // the end of central directory record: in the last 64 KB + 22 bytes
    if (fseek(f, 0, SEEK_END)) return false;
    const long size = ftell(f);
    const long tail = size < 65557 ? size : 65557;
    vector<uint8_t> buf(tail);
    fseek(f, size - tail, SEEK_SET);
    if (fread(buf.data(), 1, tail, f) != (size_t)tail) return false;
    long e = -1;
    for (long i = tail - 22; i >= 0; i--)
        if (le32(&buf[i]) == 0x06054b50) { e = i; break; }
    if (e < 0) return false;
    const uint16_t n = le16(&buf[e + 10]);
    const uint32_t cd_size = le32(&buf[e + 12]), cd_ofs = le32(&buf[e + 16]);
    vector<uint8_t> cd(cd_size);
    fseek(f, cd_ofs, SEEK_SET);
    if (fread(cd.data(), 1, cd_size, f) != cd_size) return false;
    for (uint32_t p = 0, k = 0; k < n && p + 46 <= cd_size; k++) {
        if (le32(&cd[p]) != 0x02014b50) return false;
        ZipEntry z;
        z.method = le16(&cd[p + 10]);
        z.crc = le32(&cd[p + 16]);
        z.csize = le32(&cd[p + 20]);
        z.usize = le32(&cd[p + 24]);
        const uint16_t nl = le16(&cd[p + 28]), xl = le16(&cd[p + 30]), cl = le16(&cd[p + 32]);
        z.lofs = le32(&cd[p + 42]);
        z.name.assign((const char *)&cd[p + 46], nl);
        size_t slash = z.name.find_last_of('/');          // (an entry in a folder: its name)
        if (slash != string::npos) z.name = z.name.substr(slash + 1);
        out.push_back(z);
        p += 46 + nl + xl + cl;
    }
    return true;
}

static uint8_t *zip_read(FILE *f, const ZipEntry &z, uint32_t want)
{
    if (z.usize < want || (z.method != 0 && z.method != 8)) return NULL;
    uint8_t lh[30];
    if (fseek(f, z.lofs, SEEK_SET) || fread(lh, 1, 30, f) != 30 || le32(lh) != 0x04034b50) return NULL;
    fseek(f, z.lofs + 30 + le16(lh + 26) + le16(lh + 28), SEEK_SET);
    uint8_t *src = (uint8_t *)malloc(z.csize ? z.csize : 1);
    uint8_t *dst = (uint8_t *)heap_caps_malloc(z.usize, MALLOC_CAP_8BIT);
    bool ok = src && dst && fread(src, 1, z.csize, f) == z.csize;
    if (ok) {
        if (z.method == 0) memcpy(dst, src, z.usize);
        else ok = tinfl_decompress_mem_to_mem(dst, z.usize, src, z.csize, 0) == z.usize;
    }
    if (ok) ok = mz_crc32(MZ_CRC32_INIT, dst, z.usize) == z.crc;
    free(src);
    if (!ok) { free(dst); return NULL; }
    return dst;
}

// The entry named name (case-insensitive) or with crc
static const ZipEntry *zip_find(const vector<ZipEntry> &v, const char *name, uint32_t crc)
{
    for (auto &z : v) if (crc && z.crc == crc) return &z;
    for (auto &z : v) if (name && strcasecmp(z.name.c_str(), name) == 0) return &z;
    return NULL;
}

// ---------------------------------------------------------------------------
// Loose files
// ---------------------------------------------------------------------------
static uint8_t *file_read(const string &path, uint32_t want, uint32_t *got = NULL)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = NULL;
    if (n >= (long)want) {
        b = (uint8_t *)malloc(want);
        if (b && fread(b, 1, want, f) != want) { free(b); b = NULL; }
    }
    fclose(f);
    if (b && got) *got = n;
    return b;
}

static const char *const dirs[] = {"/ql/", "/roms/ql/", "/roms/", "/", NULL};

#ifdef QL_BUILTIN_ROMS
// the ROMs built into the firmware (idf.py -DQL_ROMS_DIR=...)
extern "C" const char ql_builtin_name[];
extern "C" const unsigned char ql_builtin_sys[0xc000], ql_builtin_ipc[0x800];
#endif

bool QLroms::load(const string &romFile) {

    uint8_t *sys = NULL, *ipc = NULL;
    const string mp = FileUtils::MountPoint;
    err = "";
    name = "";

    // a .rom chosen in the menu
    if (romFile != "Auto" && romFile != "" && romFile != NO_FILE) {
        sys = file_read(romFile, K48);
        if (sys) name = romFile.substr(romFile.find_last_of('/') + 1);
        else err = "can't read " + romFile;
    }

#ifdef QL_BUILTIN_ROMS
    // Auto: the built-in ROMs first (no SD card needed); the IPC's always
    if (!sys && !(romFile != "Auto" && romFile != "" && romFile != NO_FILE)) {
        sys = (uint8_t *)malloc(K48);
        if (sys) { memcpy(sys, ql_builtin_sys, K48); name = ql_builtin_name; }
    }
    if (!ipc) {
        ipc = (uint8_t *)malloc(K2);
        if (ipc) memcpy(ipc, ql_builtin_ipc, K2);
    }
#endif
    for (int d = 0; dirs[d] && (!sys || !ipc); d++) {
        const string dir = mp + dirs[d];
        // MAME's ql.zip
        FILE *f = fopen((dir + "ql.zip").c_str(), "rb");
        if (f) {
            vector<ZipEntry> v;
            if (zip_list(f, v)) {
                if (!sys) {
                    const ZipEntry *a = zip_find(v, "ql.js 0000.ic33", 0x1bbad3b8), *b = zip_find(v, "ql.js 8000.ic34", 0xc970800e);
                    uint8_t *pa = a ? zip_read(f, *a, 0x8000) : NULL, *pb = b ? zip_read(f, *b, 0x4000) : NULL;
                    if (pa && pb) {
                        sys = (uint8_t *)malloc(K48);
                        if (sys) {
                            memcpy(sys, pa, 0x8000);
                            memcpy(sys + 0x8000, pb, 0x4000);
                            name = string(dirs[d]) + "ql.zip: JS";
                        }
                    }
                    free(pa);
                    free(pb);
                    // (or a 48 KB system ROM in it)
                    static const char *const whole[] = {"js.rom", "ql_js.rom", "jm.rom", "minerva.rom", NULL};
                    for (int w = 0; !sys && whole[w]; w++) {
                        const ZipEntry *z = zip_find(v, whole[w], 0);
                        if (z && (sys = zip_read(f, *z, K48))) name = string(dirs[d]) + "ql.zip: " + whole[w];
                    }
                }
                if (!ipc) {
                    const ZipEntry *z = zip_find(v, "ipc8049.ic24", 0x6a0d1f20);
                    if (!z) z = zip_find(v, "ipc.rom", 0);
                    if (z) ipc = zip_read(f, *z, K2);
                }
            }
            fclose(f);
        }
        // loose files
        static const char *const whole[] = {"js.rom", "ql_js.rom", "jm.rom", "minerva.rom", NULL};
        for (int w = 0; !sys && whole[w]; w++)
            if ((sys = file_read(dir + whole[w], K48))) name = string(dirs[d]) + whole[w];
        static const char *const ipcs[] = {"ipc.rom", "ipc8049.ic24", "ipc8049.rom", NULL};
        for (int w = 0; !ipc && ipcs[w]; w++) ipc = file_read(dir + ipcs[w], K2);
    }

    if (!sys && err == "") err = "no QL ROM: ql.zip (MAME) or js.rom in /ql";
    else if (!ipc) err = "no 8049 IPC ROM: ipc8049.ic24 (ql.zip) or ipc.rom in /ql";
    if (!sys || !ipc) {
        free(sys);
        free(ipc);
        return false;
    }
    free((void *)ql_rom);
    free((void *)ql_ipc_rom);
    ql_rom = sys;
    ql_ipc_rom = ipc;
    return true;

}

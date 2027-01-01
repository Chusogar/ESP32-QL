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

#ifndef QLroms_h
#define QLroms_h

#include <string>
using namespace std;

class QLroms
{
public:

    // The system ROM (48 KB) and the 8049 IPC's (2 KB) from the SD card:
    // romFile "Auto": MAME's ql.zip (ql.js 0000.ic33 + ql.js 8000.ic34 +
    // ipc8049.ic24) or js.rom / jm.rom / minerva.rom + ipc.rom, in /ql,
    // /roms/ql, /roms or the card's root; or a .rom file's path (the IPC's
    // still from there). False if they are not there (error()).
    static bool load(const string &romFile);
    static const string &error() { return err; }
    static string name;             // what was loaded ("ql.zip: JS", "minerva.rom", ...)

private:
    static string err;

};

#endif

// rom_data.h - the QL's ROMs and the cartridge in firmware: ESP32-QL loads
// the ROMs from the SD card (src/QLroms.cpp) and has no cartridge built in.
#ifndef ROM_DATA_H
#define ROM_DATA_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
extern const uint8_t *ql_rom;               // the system ROM ($0000-$BFFF), 48 KB
extern const uint8_t *ql_ipc_rom;           // the 8049 IPC's, 2 KB
extern const uint8_t *const ql_mdv_image;   // NULL: no cartridge in the firmware
extern const char ql_mdv_name[];
#ifdef __cplusplus
}
#endif
#endif

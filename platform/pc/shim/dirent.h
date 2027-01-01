// ESP32-QL PC port: directories as the SD card's FAT gives them (no "." and
// "..", d_type set); on Windows its own (pc_dirent_win.cpp)
#pragma once

#ifndef _WIN32

#include_next <dirent.h>
#include <string.h>
static inline struct dirent *ql_readdir(DIR *d)
{
    struct dirent *e;
    while ((e = readdir(d)) != NULL && (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)) {}
    return e;
}
#define readdir ql_readdir

#else

#ifdef __cplusplus
extern "C" {
#endif
#define DT_UNKNOWN 0
#define DT_DIR 4
#define DT_REG 8
struct dirent { unsigned char d_type; char d_name[260]; };
typedef struct ql_dir DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);
void rewinddir(DIR *d);
#ifdef __cplusplus
}
#endif

#endif

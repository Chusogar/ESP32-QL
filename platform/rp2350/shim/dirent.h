// ESP32-QL, the RP2350 port: directories on the microSD card (rp_fs.c)
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define DT_UNKNOWN 0
#define DT_DIR 4
#define DT_REG 8
struct dirent { unsigned char d_type; char d_name[256]; };
typedef struct ql_dir DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);
void rewinddir(DIR *d);
#ifdef __cplusplus
}
#endif

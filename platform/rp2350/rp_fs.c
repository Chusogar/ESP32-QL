/*
ESP32-QL, the RP2350 port: the C library's files and directories on the
microSD card (FatFs), under "/sd" as on the ESP32: open / read / write /
lseek / stat / unlink / rename / mkdir for newlib, and opendir / readdir.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

// (FatFs's DIR renamed: DIR is POSIX's here)
#define DIR DIR_FF
#include "ff.h"
#undef DIR
#include "pico/stdio.h"
#include "pico/time.h"
#include "dirent.h"

#define FD_FIRST 3
#define FD_MAX   8

static FATFS fs;
static bool mounted = false;
static FIL *files[FD_MAX];

// the card, mounted at the first use (and again after a failure)
bool rp_fs_mount(void)
{
    if (mounted) return true;
    mounted = f_mount(&fs, "", 1) == FR_OK;
    return mounted;
}

void rp_fs_unmount(void)
{
    if (mounted) f_mount(NULL, "", 0);
    mounted = false;
}

static int err(FRESULT r)
{
    switch (r) {
    case FR_OK: return 0;
    case FR_NO_FILE: case FR_NO_PATH: case FR_INVALID_NAME: errno = ENOENT; break;
    case FR_EXIST: errno = EEXIST; break;
    case FR_DENIED: errno = EACCES; break;
    case FR_WRITE_PROTECTED: errno = EROFS; break;
    case FR_NOT_READY: case FR_NOT_ENABLED: case FR_NO_FILESYSTEM: errno = ENODEV; break;
    case FR_TOO_MANY_OPEN_FILES: errno = EMFILE; break;
    case FR_NOT_ENOUGH_CORE: errno = ENOMEM; break;
    default: errno = EIO; break;
    }
    return -1;
}

// "/sd/ql/x.mdv" -> "/ql/x.mdv" (NULL: not on the card)
static const char *card_path(const char *path, char *buf, size_t n)
{
    if (strncmp(path, "/sd", 3) != 0 || (path[3] != 0 && path[3] != '/')) return NULL;
    const char *p = path + 3;
    size_t len = strlen(p);
    if (len >= n) return NULL;
    memcpy(buf, p, len + 1);
    while (len > 1 && buf[len - 1] == '/') buf[--len] = 0;     // (a directory's trailing '/')
    if (!len) strcpy(buf, "/");
    return rp_fs_mount() ? buf : NULL;
}

// ---------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------
int _open(const char *path, int flags, ...)
{
    char p[FF_MAX_LFN + 8];
    if (!card_path(path, p, sizeof p)) { errno = ENOENT; return -1; }
    int fd = -1;
    for (int i = 0; i < FD_MAX; i++) if (!files[i]) { fd = i; break; }
    if (fd < 0) { errno = EMFILE; return -1; }

    BYTE mode = 0;
    switch (flags & O_ACCMODE) {
    case O_RDONLY: mode = FA_READ; break;
    case O_WRONLY: mode = FA_WRITE; break;
    default: mode = FA_READ | FA_WRITE; break;
    }
    if ((flags & O_CREAT) && (flags & O_EXCL)) mode |= FA_CREATE_NEW;
    else if ((flags & O_CREAT) && (flags & O_TRUNC)) mode |= FA_CREATE_ALWAYS;
    else if (flags & O_CREAT) mode |= (flags & O_APPEND) ? FA_OPEN_APPEND : FA_OPEN_ALWAYS;
    else if (flags & O_APPEND) mode |= FA_OPEN_APPEND;
    else mode |= FA_OPEN_EXISTING;

    FIL *f = (FIL *)malloc(sizeof(FIL));
    if (!f) { errno = ENOMEM; return -1; }
    const FRESULT r = f_open(f, p, mode);
    if (r != FR_OK) { free(f); return err(r); }
    if ((flags & O_TRUNC) && !(mode & FA_CREATE_ALWAYS)) f_truncate(f);
    files[fd] = f;
    return fd + FD_FIRST;
}

static FIL *file(int fd)
{
    fd -= FD_FIRST;
    if (fd < 0 || fd >= FD_MAX || !files[fd]) { errno = EBADF; return NULL; }
    return files[fd];
}

int _close(int fd)
{
    FIL *f = file(fd);
    if (!f) return -1;
    const FRESULT r = f_close(f);
    free(f);
    files[fd - FD_FIRST] = NULL;
    return err(r);
}

int _read(int fd, char *buf, int len)
{
    if (fd == 0) return stdio_get_until(buf, len, at_the_end_of_time);
    FIL *f = file(fd);
    if (!f) return -1;
    UINT n = 0;
    const FRESULT r = f_read(f, buf, (UINT)len, &n);
    return r == FR_OK ? (int)n : err(r);
}

int _write(int fd, char *buf, int len)
{
    if (fd == 1 || fd == 2) {
        stdio_put_string(buf, len, false, true);
        return len;
    }
    FIL *f = file(fd);
    if (!f) return -1;
    UINT n = 0;
    const FRESULT r = f_write(f, buf, (UINT)len, &n);
    return r == FR_OK ? (int)n : err(r);
}

off_t _lseek(int fd, off_t pos, int whence)
{
    FIL *f = file(fd);
    if (!f) return -1;
    FSIZE_t to = (FSIZE_t)pos;
    if (whence == SEEK_CUR) to = f_tell(f) + pos;
    else if (whence == SEEK_END) to = f_size(f) + pos;
    const FRESULT r = f_lseek(f, to);
    return r == FR_OK ? (off_t)f_tell(f) : err(r);
}

int _fstat(int fd, struct stat *st)
{
    memset(st, 0, sizeof *st);
    if (fd < FD_FIRST) { st->st_mode = S_IFCHR; return 0; }
    FIL *f = file(fd);
    if (!f) return -1;
    st->st_mode = S_IFREG | 0666;
    st->st_size = (off_t)f_size(f);
    st->st_blksize = 512;
    return 0;
}

int _isatty(int fd) { return fd < FD_FIRST; }

int _stat(const char *path, struct stat *st)
{
    char p[FF_MAX_LFN + 8];
    memset(st, 0, sizeof *st);
    if (!card_path(path, p, sizeof p)) { errno = ENOENT; return -1; }
    if (!strcmp(p, "/")) { st->st_mode = S_IFDIR | 0777; return 0; }
    FILINFO fi;
    const FRESULT r = f_stat(p, &fi);
    if (r != FR_OK) return err(r);
    st->st_mode = (fi.fattrib & AM_DIR) ? (S_IFDIR | 0777) : (S_IFREG | ((fi.fattrib & AM_RDO) ? 0444 : 0666));
    st->st_size = (off_t)fi.fsize;
    st->st_blksize = 512;
    return 0;
}

int stat(const char *path, struct stat *st) { return _stat(path, st); }

int _unlink(const char *path)
{
    char p[FF_MAX_LFN + 8];
    if (!card_path(path, p, sizeof p)) { errno = ENOENT; return -1; }
    return err(f_unlink(p));
}

int unlink(const char *path) { return _unlink(path); }
int remove(const char *path) { return _unlink(path); }

int rmdir(const char *path)
{
    char p[FF_MAX_LFN + 8];
    if (!card_path(path, p, sizeof p)) { errno = ENOENT; return -1; }
    const FRESULT r = f_unlink(p);
    if (r == FR_DENIED) { errno = ENOTEMPTY; return -1; }
    return err(r);
}

int _rename(const char *from, const char *to)
{
    char a[FF_MAX_LFN + 8], b[FF_MAX_LFN + 8];
    if (!card_path(from, a, sizeof a) || !card_path(to, b, sizeof b)) { errno = ENOENT; return -1; }
    // (POSIX replaces the target; FatFs does not)
    FILINFO fi;
    if (f_stat(b, &fi) == FR_OK && !(fi.fattrib & AM_DIR)) f_unlink(b);
    return err(f_rename(a, b));
}

int rename(const char *from, const char *to) { return _rename(from, to); }

int _link(const char *from, const char *to) { (void)from; (void)to; errno = EMLINK; return -1; }

int mkdir(const char *path, mode_t mode)
{
    (void)mode;
    char p[FF_MAX_LFN + 8];
    if (!card_path(path, p, sizeof p)) { errno = ENOENT; return -1; }
    return err(f_mkdir(p));
}

int access(const char *path, int amode)
{
    struct stat st;
    if (_stat(path, &st) != 0) return -1;
    if ((amode & 2) && !(st.st_mode & 0222)) { errno = EACCES; return -1; }
    return 0;
}

char *realpath(const char *path, char *resolved)
{
    const size_t n = strlen(path) + 1;
    if (!resolved) resolved = (char *)malloc(n);
    if (resolved) memcpy(resolved, path, n);
    return resolved;
}

// ---------------------------------------------------------------------------
// Directories
// ---------------------------------------------------------------------------
struct ql_dir {
    DIR_FF d;
    struct dirent ent;
};

DIR *opendir(const char *path)
{
    char p[FF_MAX_LFN + 8];
    if (!card_path(path, p, sizeof p)) { errno = ENOENT; return NULL; }
    DIR *d = (DIR *)calloc(1, sizeof(DIR));
    if (!d) { errno = ENOMEM; return NULL; }
    const FRESULT r = f_opendir(&d->d, p);
    if (r != FR_OK) { free(d); err(r); return NULL; }
    return d;
}

struct dirent *readdir(DIR *d)
{
    FILINFO fi;
    if (f_readdir(&d->d, &fi) != FR_OK || !fi.fname[0]) return NULL;
    strncpy(d->ent.d_name, fi.fname, sizeof d->ent.d_name - 1);
    d->ent.d_name[sizeof d->ent.d_name - 1] = 0;
    d->ent.d_type = (fi.fattrib & AM_DIR) ? DT_DIR : DT_REG;
    return &d->ent;
}

void rewinddir(DIR *d)
{
    f_readdir(&d->d, NULL);
}

int closedir(DIR *d)
{
    if (!d) return -1;
    f_closedir(&d->d);
    free(d);
    return 0;
}

// FatFs's long names on the heap (FF_USE_LFN 3)
void *ff_memalloc(UINT n) { return malloc(n); }
void ff_memfree(void *p) { free(p); }

// ESP32-QL PC port: opendir / readdir on Windows, with d_type
#ifdef _WIN32
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "shim/dirent.h"

struct ql_dir {
    HANDLE h;
    WIN32_FIND_DATAA fd;
    bool have;
    char pattern[MAX_PATH + 4];
    struct dirent ent;
};

static bool find_first(DIR *d)
{
    d->h = FindFirstFileA(d->pattern, &d->fd);
    d->have = d->h != INVALID_HANDLE_VALUE;
    return d->have;
}

DIR *opendir(const char *path)
{
    DWORD a = GetFileAttributesA(path);
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) { errno = ENOENT; return NULL; }
    DIR *d = (DIR *)calloc(1, sizeof(DIR));
    if (!d) return NULL;
    size_t n = strlen(path);
    if (n > MAX_PATH - 3) { free(d); errno = ENAMETOOLONG; return NULL; }
    memcpy(d->pattern, path, n);
    if (n && path[n - 1] != '/' && path[n - 1] != '\\') d->pattern[n++] = '/';
    d->pattern[n++] = '*';
    d->pattern[n] = 0;
    find_first(d);
    return d;
}

struct dirent *readdir(DIR *d)
{
    while (d->have) {
        WIN32_FIND_DATAA f = d->fd;
        d->have = FindNextFileA(d->h, &d->fd) != 0;
        if (!strcmp(f.cFileName, ".") || !strcmp(f.cFileName, "..")) continue;
        strncpy(d->ent.d_name, f.cFileName, sizeof d->ent.d_name - 1);
        d->ent.d_name[sizeof d->ent.d_name - 1] = 0;
        d->ent.d_type = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? DT_DIR : DT_REG;
        return &d->ent;
    }
    return NULL;
}

void rewinddir(DIR *d)
{
    if (d->h != INVALID_HANDLE_VALUE) FindClose(d->h);
    find_first(d);
}

int closedir(DIR *d)
{
    if (!d) return -1;
    if (d->h != INVALID_HANDLE_VALUE) FindClose(d->h);
    free(d);
    return 0;
}
#endif

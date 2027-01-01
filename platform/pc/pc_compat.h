/*
ESP32-QL, the PC port (Windows, Linux): included before every source file.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#ifndef PC_COMPAT_H
#define PC_COMPAT_H

#define QL_PC 1

#ifdef _WIN32
#include <io.h>
#include <direct.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#define mkdir(path, mode) _mkdir(path)
#define realpath(path, resolved) _fullpath((resolved), (path), 4096)
#ifndef W_OK
#define W_OK 2
#endif
#endif

// the SD card: the folder "sd" by the program
#define MOUNT_POINT_SD "sd"

#endif

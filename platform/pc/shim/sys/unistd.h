// ESP32-QL PC port (and the RP2350's): <sys/unistd.h>
#pragma once
#ifdef QL_RP2350
#include_next <sys/unistd.h>       // (newlib's own)
#else
#include <unistd.h>
#endif

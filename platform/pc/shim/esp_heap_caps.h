// ESP32-QL PC port: one heap (the PC's)
#pragma once
#include "pc_esp.h"
#include <stdlib.h>

#define MALLOC_CAP_EXEC     (1 << 0)
#define MALLOC_CAP_32BIT    (1 << 1)
#define MALLOC_CAP_8BIT     (1 << 2)
#define MALLOC_CAP_DMA      (1 << 3)
#define MALLOC_CAP_SPIRAM   (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_DEFAULT  (1 << 12)

typedef struct {
    size_t total_free_bytes, total_allocated_bytes, largest_free_block, minimum_free_bytes;
    size_t allocated_blocks, free_blocks, total_blocks;
} multi_heap_info_t;

static inline void *heap_caps_malloc(size_t n, uint32_t caps) { (void)caps; return malloc(n); }
static inline void *heap_caps_calloc(size_t c, size_t n, uint32_t caps) { (void)caps; return calloc(c, n); }
static inline void heap_caps_free(void *p) { free(p); }
static inline size_t heap_caps_get_free_size(uint32_t caps) { (void)caps; return 4u << 20; }
static inline size_t heap_caps_get_total_size(uint32_t caps) { (void)caps; return 4u << 20; }
static inline size_t heap_caps_get_largest_free_block(uint32_t caps) { (void)caps; return 4u << 20; }
static inline size_t heap_caps_get_minimum_free_size(uint32_t caps) { (void)caps; return 4u << 20; }
static inline void heap_caps_get_info(multi_heap_info_t *i, uint32_t caps) {
    (void)caps; memset(i, 0, sizeof *i); i->total_free_bytes = i->largest_free_block = i->minimum_free_bytes = 4u << 20;
}

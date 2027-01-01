/*
ESP32-QL, the RP2350 port: what the emulator asks of FreeRTOS and the ESP32
(no threads here: one core runs the emulator, the other the DVI), the timer,
the restart, the NVS as a file on the card (/sd/ql/esp32-ql.ini).

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "freertos/FreeRTOS.h"
#include "nvs.h"

#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include <malloc.h>

#include <map>
#include <string>
#include <vector>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>

using namespace std;

extern "C" int64_t esp_timer_get_time(void) { return (int64_t)time_us_64(); }
extern "C" TickType_t xTaskGetTickCount(void) { return (TickType_t)(time_us_64() / 1000); }

// a wait: the USB keyboard keeps working
extern "C" void vTaskDelay(TickType_t ticks)
{
    const uint64_t until = time_us_64() + (uint64_t)(ticks ? ticks : 1) * 1000;
    do {
        rp_usb_poll();
        sleep_us(200);
    } while (time_us_64() < until);
}

extern "C" const char *esp_get_idf_version(void) { return "RP2350 (pico-sdk)"; }

extern "C" void esp_restart(void)
{
    watchdog_reboot(0, 0, 10);
    for (;;) tight_loop_contents();
}

// the heap's free bytes (OSD's information)
extern "C" size_t rp_heap_free(void)
{
    extern char __StackLimit, __bss_end__;
    const struct mallinfo m = mallinfo();
    return (size_t)(&__StackLimit - &__bss_end__) - m.uordblks;
}

// ---------------------------------------------------------------------------
// Tasks: none (the emulator's are built without them, QL_NO_TASKS)
// ---------------------------------------------------------------------------
extern "C" BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack, void *arg,
                                              UBaseType_t prio, TaskHandle_t *handle, BaseType_t core)
{
    (void)fn; (void)stack; (void)arg; (void)prio; (void)core;
    printf("task %s: no tasks on the RP2350\n", name);
    if (handle) *handle = NULL;
    return pdFALSE;
}

extern "C" BaseType_t xTaskCreate(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio, TaskHandle_t *handle)
{
    return xTaskCreatePinnedToCore(fn, name, stack, arg, prio, handle, 0);
}

extern "C" void vTaskDelete(TaskHandle_t t) { (void)t; for (;;) vTaskDelay(1000); }
extern "C" UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t) { (void)t; return 0; }

// ---------------------------------------------------------------------------
// Queues: a ring (one core, so no locks; a full or empty queue does not wait)
// ---------------------------------------------------------------------------
struct pc_queue {
    vector<uint8_t> buf;
    size_t len, size, head, count;
};

extern "C" QueueHandle_t xQueueCreate(UBaseType_t len, UBaseType_t item_size)
{
    pc_queue *q = new pc_queue;
    q->buf.resize((size_t)len * item_size);
    q->len = len;
    q->size = item_size;
    q->head = q->count = 0;
    return q;
}

extern "C" BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t wait)
{
    (void)wait;
    if (q->count == q->len) return pdFALSE;
    memcpy(&q->buf[((q->head + q->count) % q->len) * q->size], item, q->size);
    q->count++;
    return pdTRUE;
}

extern "C" BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t wait)
{
    const uint64_t until = time_us_64() + (uint64_t)wait * 1000;
    while (!q->count) {
        if (wait != portMAX_DELAY && time_us_64() >= until) return pdFALSE;
        vTaskDelay(1);
    }
    memcpy(item, &q->buf[q->head * q->size], q->size);
    q->head = (q->head + 1) % q->len;
    q->count--;
    return pdTRUE;
}

extern "C" UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q) { return (UBaseType_t)q->count; }

// ---------------------------------------------------------------------------
// NVS: "key=value" lines in /sd/ql/esp32-ql.ini (without a card, the
// settings last until the power goes)
// ---------------------------------------------------------------------------
static map<string, string> nvs;
static bool nvs_loaded = false;
static const char *NVS_FILE = "/sd/ql/esp32-ql.ini";

static void nvs_load()
{
    if (nvs_loaded) return;
    nvs_loaded = true;
    FILE *f = fopen(NVS_FILE, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        string s = line;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        const size_t eq = s.find('=');
        if (eq == string::npos || s[0] == '#' || s[0] == '[') continue;
        nvs[s.substr(0, eq)] = s.substr(eq + 1);
    }
    fclose(f);
}

extern "C" esp_err_t nvs_open(const char *ns, nvs_open_mode_t mode, nvs_handle_t *h)
{
    (void)ns; (void)mode;
    nvs_load();
    *h = 1;
    return ESP_OK;
}

extern "C" void nvs_close(nvs_handle_t h) { (void)h; }

extern "C" esp_err_t nvs_commit(nvs_handle_t h)
{
    (void)h;
    mkdir("/sd/ql", 0775);
    FILE *f = fopen(NVS_FILE, "w");
    if (!f) return ESP_FAIL;
    fprintf(f, "# ESP32-QL's settings (the ESP32's NVS)\n[storage]\n");
    for (auto &kv : nvs) fprintf(f, "%s=%s\n", kv.first.c_str(), kv.second.c_str());
    fclose(f);
    return ESP_OK;
}

extern "C" esp_err_t nvs_get_str(nvs_handle_t h, const char *key, char *out, size_t *len)
{
    (void)h;
    auto it = nvs.find(key);
    if (it == nvs.end()) return ESP_ERR_NVS_NOT_FOUND;
    const size_t need = it->second.size() + 1;
    if (!out) { *len = need; return ESP_OK; }
    if (*len < need) return ESP_FAIL;
    memcpy(out, it->second.c_str(), need);
    *len = need;
    return ESP_OK;
}

extern "C" esp_err_t nvs_set_str(nvs_handle_t h, const char *key, const char *value)
{
    (void)h;
    nvs[key] = value;
    return ESP_OK;
}

template <typename T> static esp_err_t get_int(const char *key, T *v)
{
    auto it = nvs.find(key);
    if (it == nvs.end()) return ESP_ERR_NVS_NOT_FOUND;
    *v = (T)strtol(it->second.c_str(), NULL, 10);
    return ESP_OK;
}

template <typename T> static esp_err_t set_int(const char *key, T v)
{
    nvs[key] = to_string((long)v);
    return ESP_OK;
}

extern "C" esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *v) { (void)h; return get_int(key, v); }
extern "C" esp_err_t nvs_get_i8(nvs_handle_t h, const char *key, int8_t *v) { (void)h; return get_int(key, v); }
extern "C" esp_err_t nvs_get_u16(nvs_handle_t h, const char *key, uint16_t *v) { (void)h; return get_int(key, v); }
extern "C" esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t v) { (void)h; return set_int(key, v); }
extern "C" esp_err_t nvs_set_i8(nvs_handle_t h, const char *key, int8_t v) { (void)h; return set_int(key, v); }
extern "C" esp_err_t nvs_set_u16(nvs_handle_t h, const char *key, uint16_t v) { (void)h; return set_int(key, v); }

/*
ESP32-QL, the PC port: FreeRTOS's tasks and queues on std::thread, the
ESP32's timer, its NVS as a text file, its restart.

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.
*/
#include "freertos/FreeRTOS.h"
#include "nvs.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <functional>
#include <string.h>
#include <stdlib.h>

using namespace std;

// ---------------------------------------------------------------------------
// Time
// ---------------------------------------------------------------------------
static const auto t_start = chrono::steady_clock::now();

extern "C" int64_t esp_timer_get_time(void)
{
    return chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - t_start).count();
}

extern "C" TickType_t xTaskGetTickCount(void)
{
    return (TickType_t)(esp_timer_get_time() / 1000);
}

extern "C" void vTaskDelay(TickType_t ticks)
{
    this_thread::sleep_for(chrono::milliseconds(ticks ? ticks : 1));
}

extern "C" const char *esp_get_idf_version(void) { return "PC (SDL2)"; }

// the restart: the program again (pc_main.cpp)
void pc_restart();
extern "C" void esp_restart(void) { pc_restart(); for (;;) vTaskDelay(1000); }

// ---------------------------------------------------------------------------
// Tasks
// ---------------------------------------------------------------------------
extern "C" BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack, void *arg,
                                              UBaseType_t prio, TaskHandle_t *handle, BaseType_t core)
{
    (void)name; (void)stack; (void)prio; (void)core;
    thread t(fn, arg);
    if (handle) *handle = (TaskHandle_t)(uintptr_t)1;
    t.detach();
    return pdPASS;
}

extern "C" BaseType_t xTaskCreate(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio, TaskHandle_t *handle)
{
    return xTaskCreatePinnedToCore(fn, name, stack, arg, prio, handle, tskNO_AFFINITY);
}

// (a task deleting itself: its thread sleeps for good; the emulator's tasks never end)
extern "C" void vTaskDelete(TaskHandle_t t)
{
    (void)t;
    for (;;) this_thread::sleep_for(chrono::hours(1));
}

extern "C" UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t) { (void)t; return 0; }

// ---------------------------------------------------------------------------
// Queues
// ---------------------------------------------------------------------------
struct pc_queue {
    mutex m;
    condition_variable cv;
    deque<vector<uint8_t>> items;
    size_t len, size;
};

extern "C" QueueHandle_t xQueueCreate(UBaseType_t len, UBaseType_t item_size)
{
    pc_queue *q = new pc_queue;
    q->len = len;
    q->size = item_size;
    return q;
}

static bool wait_for(unique_lock<mutex> &l, condition_variable &cv, TickType_t wait, const std::function<bool()> &ok)
{
    if (wait == portMAX_DELAY) { cv.wait(l, ok); return true; }
    return cv.wait_for(l, chrono::milliseconds(wait), ok);
}

extern "C" BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t wait)
{
    unique_lock<mutex> l(q->m);
    if (!wait_for(l, q->cv, wait, [q] { return q->items.size() < q->len; })) return pdFALSE;
    const uint8_t *p = (const uint8_t *)item;
    q->items.emplace_back(p, p + q->size);
    q->cv.notify_all();
    return pdTRUE;
}

extern "C" BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t wait)
{
    unique_lock<mutex> l(q->m);
    if (!wait_for(l, q->cv, wait, [q] { return !q->items.empty(); })) return pdFALSE;
    memcpy(item, q->items.front().data(), q->size);
    q->items.pop_front();
    q->cv.notify_all();
    return pdTRUE;
}

extern "C" UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q)
{
    lock_guard<mutex> l(q->m);
    return (UBaseType_t)q->items.size();
}

// ---------------------------------------------------------------------------
// NVS: "key=value" lines in esp32-ql.ini, by the program
// ---------------------------------------------------------------------------
static map<string, string> nvs;
static bool nvs_loaded = false;
static mutex nvs_m;
static const char *NVS_FILE = "esp32-ql.ini";

static void nvs_load()
{
    if (nvs_loaded) return;
    nvs_loaded = true;
    FILE *f = fopen(NVS_FILE, "r");
    if (!f) return;
    char line[1024];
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
    lock_guard<mutex> l(nvs_m);
    nvs_load();
    *h = 1;
    return ESP_OK;
}

extern "C" void nvs_close(nvs_handle_t h) { (void)h; }

extern "C" esp_err_t nvs_commit(nvs_handle_t h)
{
    (void)h;
    lock_guard<mutex> l(nvs_m);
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
    lock_guard<mutex> l(nvs_m);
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
    lock_guard<mutex> l(nvs_m);
    nvs[key] = value;
    return ESP_OK;
}

template <typename T> static esp_err_t get_int(const char *key, T *v)
{
    lock_guard<mutex> l(nvs_m);
    auto it = nvs.find(key);
    if (it == nvs.end()) return ESP_ERR_NVS_NOT_FOUND;
    *v = (T)strtol(it->second.c_str(), NULL, 10);
    return ESP_OK;
}

template <typename T> static esp_err_t set_int(const char *key, T v)
{
    lock_guard<mutex> l(nvs_m);
    nvs[key] = to_string((long)v);
    return ESP_OK;
}

extern "C" esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *v) { (void)h; return get_int(key, v); }
extern "C" esp_err_t nvs_get_i8(nvs_handle_t h, const char *key, int8_t *v) { (void)h; return get_int(key, v); }
extern "C" esp_err_t nvs_get_u16(nvs_handle_t h, const char *key, uint16_t *v) { (void)h; return get_int(key, v); }
extern "C" esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t v) { (void)h; return set_int(key, v); }
extern "C" esp_err_t nvs_set_i8(nvs_handle_t h, const char *key, int8_t v) { (void)h; return set_int(key, v); }
extern "C" esp_err_t nvs_set_u16(nvs_handle_t h, const char *key, uint16_t v) { (void)h; return set_int(key, v); }

/* =========================================================
 * Module  : floor_history (service)
 * Purpose : See floor_history.h.
 * ========================================================= */
#include "services/floor_history.h"
#include "core/clock.h"

#include <cstring>
#include "nvs.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace {

constexpr const char* NVS_NS   = "fhist";
constexpr uint32_t    SAVE_MS  = 10000;      // at most one flash write per 10 s

struct Store {                               // what goes to NVS
    uint16_t head;                           // next write position
    uint16_t count;
    floor_history::Event ev[floor_history::CAPACITY];
};

Store             s_st = {};
uint16_t          s_boot = 0;
bool              s_dirty = false;
uint32_t          s_last_save = 0;
SemaphoreHandle_t s_lock = nullptr;

void save()
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ring", &s_st, sizeof s_st);
    nvs_commit(h);
    nvs_close(h);
}

} // namespace

namespace floor_history {

void init()
{
    s_lock = xSemaphoreCreateMutex();
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        size_t n = sizeof s_st;
        if (nvs_get_blob(h, "ring", &s_st, &n) != ESP_OK || n != sizeof s_st) memset(&s_st, 0, sizeof s_st);
        nvs_get_u16(h, "boot", &s_boot);
        s_boot++;
        nvs_set_u16(h, "boot", s_boot);
        nvs_commit(h);
        nvs_close(h);
    }
}

void add(Type t, int from, int to, int rssi, int hits, int extra)
{
    if (!s_lock) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    Event& e = s_st.ev[s_st.head];
    e.up_s  = (uint32_t)(esp_timer_get_time() / 1000000);
    e.boot  = s_boot;
    e.type  = t;
    e.from  = (int8_t)from;
    e.to    = (int8_t)to;
    e.rssi  = (int8_t)rssi;
    e.hits  = (uint8_t)(hits > 255 ? 255 : hits);
    e.extra = (int8_t)extra;
    s_st.head = (s_st.head + 1) % CAPACITY;
    if (s_st.count < CAPACITY) s_st.count++;
    s_dirty = true;
    xSemaphoreGive(s_lock);
}

void update()
{
    if (!s_dirty || !clock_ms::elapsed(s_last_save, SAVE_MS)) return;
    s_last_save = clock_ms::now();
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_dirty = false;
    save();
    xSemaphoreGive(s_lock);
}

int list(Event* out, int max)
{
    if (!s_lock) return 0;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    int n = s_st.count < max ? s_st.count : max;
    int start = (s_st.head + CAPACITY - s_st.count) % CAPACITY;
    start = (start + (s_st.count - n)) % CAPACITY;           // newest n if max is small
    for (int i = 0; i < n; i++) out[i] = s_st.ev[(start + i) % CAPACITY];
    xSemaphoreGive(s_lock);
    return n;
}

void clear()
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memset(&s_st, 0, sizeof s_st);
    save();
    s_dirty = false;
    xSemaphoreGive(s_lock);
}

uint16_t boot_number() { return s_boot; }

const char* name(Type t)
{
    switch (t) {
        case Type::Boot:        return "BOOT";
        case Type::First:       return "FIRST FIX";
        case Type::Switch:      return "SWITCH";
        case Type::BlockParked: return "BLOCKED";
        case Type::BlockMargin: return "BLOCKED";
        case Type::Moving:      return "moving";
        case Type::Stopped:     return "stopped";
        case Type::ScanOn:      return "scan on";
        case Type::ScanOff:     return "scan off";
    }
    return "?";
}

} // namespace floor_history

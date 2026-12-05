/* =========================================================
 * Module  : beacons (service)
 * Purpose : See beacons.h.
 * ========================================================= */
#include "services/beacons.h"

#include <cstdio>
#include <cstring>
#include <cctype>
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"

static const char* TAG = "beacons";

namespace beacons {

const uint8_t PACKCHECK_UUID[16] = {
    0xEC, 0x67, 0x50, 0x3A, 0x6A, 0xF9, 0x46, 0xE5,
    0x93, 0x75, 0x3F, 0x48, 0x7B, 0x74, 0x0A, 0x7F,
};

} // namespace beacons

namespace {

constexpr const char* NVS_NS  = "beacons";
constexpr const char* NVS_KEY = "list";

beacons::Entry    s_list[beacons::MAX_ENTRIES];
int               s_count = 0;
SemaphoreHandle_t s_lock = nullptr;

struct Lock {
    Lock()  { if (s_lock) xSemaphoreTake(s_lock, portMAX_DELAY); }
    ~Lock() { if (s_lock) xSemaphoreGive(s_lock); }
};

int find(const uint8_t mac[6])
{
    for (int i = 0; i < s_count; i++)
        if (memcmp(s_list[i].mac, mac, 6) == 0) return i;
    return -1;
}

bool save()
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = s_count
        ? nvs_set_blob(h, NVS_KEY, s_list, s_count * sizeof(beacons::Entry))
        : nvs_erase_key(h, NVS_KEY);
    if (e == ESP_ERR_NVS_NOT_FOUND) e = ESP_OK;          // erasing an empty list
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) ESP_LOGE(TAG, "Save failed: %s", esp_err_to_name(e));
    return e == ESP_OK;
}

} // namespace

namespace beacons {

bool init()
{
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return false;
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        size_t n = sizeof s_list;
        if (nvs_get_blob(h, NVS_KEY, s_list, &n) == ESP_OK) s_count = n / sizeof(Entry);
        nvs_close(h);
    }
    ESP_LOGI(TAG, "%d beacon(s) registered by MAC; iBeacons with the PackCheck UUID "
                  "need no registration", s_count);
    return true;
}

int lookup(const uint8_t mac[6])
{
    Lock l;
    int i = find(mac);
    return i < 0 ? -1 : s_list[i].floor;
}

bool add(const uint8_t mac[6], int floor)
{
    if (!logic::floor_valid(floor)) return false;    // also keeps it in int8_t range
    Lock l;
    int i = find(mac);
    if (i < 0) {
        if (s_count >= MAX_ENTRIES) return false;
        i = s_count++;
        memcpy(s_list[i].mac, mac, 6);
    }
    s_list[i].floor = (int8_t)floor;
    return save();
}

bool remove(const uint8_t mac[6])
{
    Lock l;
    int i = find(mac);
    if (i < 0) return false;
    s_list[i] = s_list[--s_count];
    return save();
}

int list(Entry* out, int max)
{
    Lock l;
    int n = s_count < max ? s_count : max;
    memcpy(out, s_list, n * sizeof(Entry));
    return n;
}

bool parse_mac(const char* s, uint8_t mac[6])
{
    unsigned v[6];
    char tail;
    if (sscanf(s, "%2x:%2x:%2x:%2x:%2x:%2x%c", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &tail) != 6)
        return false;
    for (int i = 0; i < 6; i++) mac[i] = (uint8_t)v[i];
    return true;
}

void format_mac(const uint8_t mac[6], char out[18])
{
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

} // namespace beacons

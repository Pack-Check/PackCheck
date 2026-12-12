/* =========================================================
 * Module  : cart_config (net)
 * Purpose : See cart_config.h.
 * ========================================================= */
#include "net/cart_config.h"
#include "logic/mqtt_topics.h"

#include <atomic>
#include <cctype>
#include <cstring>
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"

static const char* TAG = "cart_cfg";

namespace {

constexpr const char* NVS_NS = "cart";

cart_config::Config   s_cfg = {};
SemaphoreHandle_t     s_lock = nullptr;
std::atomic<uint32_t> s_gen{0};

bool read_str(nvs_handle_t h, const char* key, char* out, size_t len)
{
    size_t n = len;
    if (nvs_get_str(h, key, out, &n) != ESP_OK) { out[0] = 0; return false; }
    return true;
}

} // namespace

namespace cart_config {

bool init()
{
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return false;

    Config c = {};
    c.port = DEFAULT_PORT;
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        read_str(h, "hotel_id", c.hotel_id, sizeof c.hotel_id);
        read_str(h, "id",       c.cart_id,  sizeof c.cart_id);
        read_str(h, "host",     c.host,     sizeof c.host);
        read_str(h, "user",     c.user,     sizeof c.user);
        read_str(h, "pass",     c.pass,     sizeof c.pass);
        uint16_t p;
        if (nvs_get_u16(h, "port", &p) == ESP_OK && p) c.port = p;
        nvs_close(h);
    }
    if (c.hotel_id[0] && !valid_hotel_id(c.hotel_id)) {
        ESP_LOGW(TAG, "Ignoring invalid stored hotel_id \"%s\"", c.hotel_id);
        c.hotel_id[0] = 0;
    }
    s_cfg = c;
    if (provisioned()) {
        if (c.hotel_id[0]) {
            ESP_LOGI(TAG, "Hotel %s, Cart \"%s\", broker %s:%u, user \"%s\"",
                     c.hotel_id, c.cart_id, c.host, c.port, c.user);
        } else {
            ESP_LOGW(TAG, "Cart \"%s\", broker %s:%u (legacy topics: no Hotel ID set, run 'provision')",
                     c.cart_id, c.host, c.port);
        }
    } else {
        ESP_LOGW(TAG, "Not provisioned: type 'provision' in the serial monitor");
    }
    return true;
}

bool provisioned()
{
    Config c = get();
    return c.cart_id[0] && c.host[0];
}

Config get()
{
    Config c;
    if (s_lock) xSemaphoreTake(s_lock, portMAX_DELAY);
    c = s_cfg;
    if (s_lock) xSemaphoreGive(s_lock);
    return c;
}

bool valid_hotel_id(const char* s)
{
    return logic::valid_hotel_id(s);
}

bool valid_cart_id(const char* s)
{
    return logic::valid_cart_id(s);
}

bool valid_host(const char* s)
{
    size_t n = strlen(s);
    if (n == 0 || n > 127) return false;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '.') return false;
    return true;
}

bool save(const Config& c)
{
    if ((c.hotel_id[0] && !valid_hotel_id(c.hotel_id))
            || !valid_cart_id(c.cart_id)
            || !valid_host(c.host)
            || c.port == 0) {
        return false;
    }
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = ESP_OK;
    if (c.hotel_id[0]) {
        e = nvs_set_str(h, "hotel_id", c.hotel_id);
    } else {
        esp_err_t erase_err = nvs_erase_key(h, "hotel_id");
        if (erase_err != ESP_OK && erase_err != ESP_ERR_NVS_NOT_FOUND) e = erase_err;
    }
    if (e == ESP_OK) e = nvs_set_str(h, "id", c.cart_id);
    if (e == ESP_OK) e = nvs_set_str(h, "host", c.host);
    if (e == ESP_OK) e = nvs_set_u16(h, "port", c.port);
    if (e == ESP_OK) e = nvs_set_str(h, "user", c.user);
    if (e == ESP_OK) e = nvs_set_str(h, "pass", c.pass);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "Save failed: %s", esp_err_to_name(e));
        return false;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_cfg = c;
    xSemaphoreGive(s_lock);
    s_gen++;
    return true;
}

bool clear()
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
    nvs_erase_all(h);
    nvs_commit(h);
    nvs_close(h);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_cfg = {};
    s_cfg.port = DEFAULT_PORT;
    xSemaphoreGive(s_lock);
    s_gen++;
    return true;
}

uint32_t generation() { return s_gen; }

} // namespace cart_config

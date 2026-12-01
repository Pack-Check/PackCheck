/* =========================================================
 * Module  : ota (net)
 * Purpose : See ota.h.
 * ========================================================= */
#include "net/ota.h"
#include "net/ota_config.h"
#include "net/net_bus.h"
#include "net/wifi.h"
#include "services/ble_scan.h"
#include "services/battery.h"
#include "core/clock.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_system.h"
#include "nvs.h"

static const char* TAG = "ota";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t CONFIRM_WITHIN_MS = 10 * 60 * 1000;  // new firmware must reach MQTT
constexpr int      MIN_BATTERY_PCT   = 20;              // when the gauge is readable
constexpr uint32_t TASK_STACK        = 8192;
constexpr UBaseType_t TASK_PRIO      = 3;
constexpr const char* NVS_NS         = "ota";

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
std::atomic<ota::State> s_state{ota::State::Idle};
char s_target[32] = "";
char s_url[256]   = "";
SemaphoreHandle_t s_lock = nullptr;

bool     s_pending_verify = false;      // booted a fresh update, not confirmed yet
bool     s_confirmed = false;

// Report for .../ota/state
char     s_report[200] = "";
bool     s_report_due = false;
int      s_last_reported_pct = -1;

const char* running_version() { return esp_app_get_description()->version; }

void report(const char* state, const char* version, int progress, const char* reason)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    int n = snprintf(s_report, sizeof s_report, "{\"state\":\"%s\",\"version\":\"%s\",\"fw\":\"%s\"",
                     state, version, running_version());
    if (progress >= 0 && n < (int)sizeof s_report)
        n += snprintf(s_report + n, sizeof s_report - n, ",\"progress\":%d", progress);
    if (reason && reason[0] && n < (int)sizeof s_report)
        n += snprintf(s_report + n, sizeof s_report - n, ",\"reason\":\"%s\"", reason);
    if (n < (int)sizeof s_report) snprintf(s_report + n, sizeof s_report - n, "}");
    s_report_due = true;
    xSemaphoreGive(s_lock);
}

void nvs_target(const char* v)            // remember what we are installing (or clear)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    if (v) nvs_set_str(h, "target", v); else nvs_erase_key(h, "target");
    nvs_commit(h);
    nvs_close(h);
}

void finish_failed(const char* reason)
{
    ESP_LOGE(TAG, "Update to %s FAILED: %s", s_target, reason);
    s_state = ota::State::Failed;
    report("FAILED", s_target, -1, reason);
    net_bus::set_ota_busy(false);
    net_bus::set_ota_progress(0);
    ble_scan::inhibit(false);
}

// ---------------------------------------------------------
// SECTION: Download + install (own task: it blocks on the network)
// ---------------------------------------------------------
void ota_task(void*)
{
    ESP_LOGI(TAG, "Downloading %s from %s", s_target, s_url);
    report("DOWNLOADING", s_target, 0, nullptr);

    esp_http_client_config_t http = {};
    http.url = s_url;
    http.crt_bundle_attach = esp_crt_bundle_attach;     // GitHub's certificate chain
    http.timeout_ms = 15000;
    http.buffer_size = 8192;                            // GitHub redirect headers are long
    http.buffer_size_tx = 2048;
    http.keep_alive_enable = true;
    http.max_redirection_count = 5;

    esp_https_ota_config_t cfg = {};
    cfg.http_config = &http;

    esp_https_ota_handle_t h = nullptr;
    esp_err_t err = esp_https_ota_begin(&cfg, &h);
    if (err != ESP_OK) {
        finish_failed(esp_err_to_name(err));
        vTaskDelete(nullptr);
        return;
    }

    // The image must say it is the version we were asked for
    esp_app_desc_t desc;
    if (esp_https_ota_get_img_desc(h, &desc) == ESP_OK && strcmp(desc.version, s_target) != 0) {
        esp_https_ota_abort(h);
        char why[96];
        snprintf(why, sizeof why, "file is version %.31s, expected %.31s", desc.version, s_target);
        finish_failed(why);
        vTaskDelete(nullptr);
        return;
    }

    int total = esp_https_ota_get_image_size(h);
    while ((err = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
        int done = esp_https_ota_get_image_len_read(h);
        int pct = total > 0 ? done * 100 / total : 0;
        net_bus::set_ota_progress(pct);
        if (pct / 25 != s_last_reported_pct / 25) {            // 0, 25, 50, 75 %
            s_last_reported_pct = pct;
            ESP_LOGI(TAG, "Downloading %s: %d%%", s_target, pct);
            report("DOWNLOADING", s_target, pct, nullptr);
        }
    }

    if (err == ESP_OK && esp_https_ota_is_complete_data_received(h)) {
        err = esp_https_ota_finish(h);          // checks the image AND its signature
    } else {
        esp_https_ota_abort(h);
        if (err == ESP_OK) err = ESP_FAIL;
    }

    if (err != ESP_OK) {
        finish_failed(err == ESP_ERR_OTA_VALIDATE_FAILED
                      ? "image rejected (not signed with the team key, or damaged)"
                      : esp_err_to_name(err));
        vTaskDelete(nullptr);
        return;
    }

    net_bus::set_ota_progress(100);
    nvs_target(s_target);
    s_state = ota::State::Rebooting;
    ESP_LOGI(TAG, "Update to %s installed and signature OK: restarting", s_target);
    report("REBOOTING", s_target, 100, nullptr);
    vTaskDelay(pdMS_TO_TICKS(3000));            // let the report reach the broker
    esp_restart();
}

} // namespace

namespace ota {

void init()
{
    s_lock = xSemaphoreCreateMutex();

    // Did we just boot a fresh update that still needs confirming?
    const esp_partition_t* run = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    s_pending_verify = esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
    if (s_pending_verify)
        ESP_LOGW(TAG, "New firmware %s on trial: must reach the server within %lu min or it rolls back",
                 running_version(), (unsigned long)(CONFIRM_WITHIN_MS / 60000));

    // Result of the last update we started
    nvs_handle_t h;
    char tgt[32] = "";
    size_t n = sizeof tgt;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_str(h, "target", tgt, &n) != ESP_OK) tgt[0] = 0;
        nvs_close(h);
    }
    if (tgt[0]) {
        snprintf(s_target, sizeof s_target, "%s", tgt);
        if (strcmp(tgt, running_version()) == 0) {
            ESP_LOGI(TAG, "Updated to %s", tgt);
            report("UPDATED", tgt, -1, nullptr);
        } else {
            ESP_LOGE(TAG, "Update to %s did not start properly: back on %s (rolled back)",
                     tgt, running_version());
            report("ROLLED_BACK", tgt, -1, "new firmware failed to start or reach the server");
        }
        nvs_target(nullptr);
    }
}

bool request(const char* version, const char* url, char* why, size_t why_len)
{
    auto refuse = [&](const char* r) {
        snprintf(why, why_len, "%s", r);
        ESP_LOGW(TAG, "Update request refused: %s", r);
        report("FAILED", version ? version : "", -1, r);
        return false;
    };
    if (!version || !version[0] || strlen(version) >= sizeof s_target) return refuse("bad version");
    if (!url || strlen(url) >= sizeof s_url) return refuse("bad url");
    if (strncmp(url, ota_config::URL_PREFIX, strlen(ota_config::URL_PREFIX)) != 0)
        return refuse("url not allowed (only the PackCheck firmware releases)");
    State now = s_state;
    if (now == State::Downloading || now == State::Rebooting) return refuse("an update is already running");
    if (strcmp(version, running_version()) == 0) {
        snprintf(why, why_len, "already on %s", version);
        ESP_LOGI(TAG, "Already running %s: nothing to do", version);
        report("ALREADY", version, -1, nullptr);
        return true;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(s_target, sizeof s_target, "%s", version);
    snprintf(s_url, sizeof s_url, "%s", url);
    xSemaphoreGive(s_lock);
    s_state = State::Waiting;
    s_last_reported_pct = -1;
    ESP_LOGI(TAG, "Update to %s scheduled: starts when the cart is idle and parked", version);
    report("WAITING", version, -1, nullptr);
    snprintf(why, why_len, "scheduled");
    return true;
}

void update()
{
    // Trial firmware that never reached the server: restart -> rollback
    if (s_pending_verify && !s_confirmed && clock_ms::now() > CONFIRM_WITHIN_MS) {
        ESP_LOGE(TAG, "New firmware did not reach the server in time: restarting to roll back");
        vTaskDelay(pdMS_TO_TICKS(200));
        esp_restart();
    }

    if (s_state != State::Waiting) return;
    if (!net_bus::app_idle() || !wifi::connected()) return;
    if (battery::volts() > 0 && battery::percent() < MIN_BATTERY_PCT) return;

    s_state = State::Downloading;
    net_bus::set_ota_busy(true);
    net_bus::set_ota_progress(0);
    ble_scan::inhibit(true);                  // give Wi-Fi the whole radio
    if (xTaskCreatePinnedToCore(ota_task, "ota", TASK_STACK, nullptr, TASK_PRIO, nullptr, 0) != pdPASS)
        finish_failed("could not start the update task");
}

void on_mqtt_connected()
{
    if (!s_pending_verify || s_confirmed) return;
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
        s_confirmed = true;
        ESP_LOGI(TAG, "Firmware %s confirmed (reached the server): no rollback", running_version());
    }
}

State state()          { return s_state; }
const char* target()   { return s_target; }

const char* name(State s)
{
    switch (s) {
        case State::Idle:        return "IDLE";
        case State::Waiting:     return "WAITING";
        case State::Downloading: return "DOWNLOADING";
        case State::Rebooting:   return "REBOOTING";
        case State::Failed:      return "FAILED";
    }
    return "?";
}

bool take_report(char* out, size_t len)
{
    if (!s_lock || !s_report_due) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(out, len, "%s", s_report);
    s_report_due = false;
    xSemaphoreGive(s_lock);
    return true;
}

} // namespace ota

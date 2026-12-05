/* =========================================================
 * Module  : ota (net)
 * Purpose : See ota.h.
 * ========================================================= */
#include "net/ota.h"
#include "net/ota_config.h"
#include "net/net_bus.h"
#include "net/wifi.h"
#include "net/mqtt_link.h"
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
#include "cJSON.h"
#include "esp_heap_caps.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"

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
// Network trouble (no answer, dropped download) is retried this many
// times, after these pauses, before the update is reported FAILED.
// A wrong signature, wrong version or missing file is never retried.
constexpr int      MAX_RETRIES       = 3;
constexpr uint32_t RETRY_PAUSE_MS[MAX_RETRIES] = { 30 * 1000, 2 * 60 * 1000, 5 * 60 * 1000 };
constexpr uint32_t GOODBYE_WAIT_MS   = 5000;            // max wait for the clean MQTT goodbye

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
std::atomic<ota::State> s_state{ota::State::Idle};
char s_target[32] = "";
char s_url[256]   = "";
// s_lock guards s_target, s_url, s_report AND every change of s_state
// between Idle/Waiting/Failed and Downloading: request() (MQTT task or
// console) and update() (net task) run on different tasks, so the
// "is a download running?" check and the change that follows must be
// one step. While Downloading, only ota_task touches s_target/s_url.
// Never call report() while holding s_lock (it takes the lock itself);
// under the lock use build_report() before it + store_report_locked().
SemaphoreHandle_t s_lock = nullptr;

int      s_retries = 0;                 // retries used for the current request
uint32_t s_wait_since = 0, s_wait_ms = 0; // pause before the next attempt (0 = none)

// What the download is talking to (for the log; set by the HTTP events)
char     s_host[96] = "";
int      s_http_status = 0;

bool     s_pending_verify = false;      // booted a fresh update, not confirmed yet
bool     s_confirmed = false;

// Report for .../ota/state
char     s_report[256] = "";
bool     s_report_due = false;
int      s_last_reported_pct = -1;

const char* running_version() { return esp_app_get_description()->version; }

// Builds the .../ota/state JSON with cJSON: 'version' comes from MQTT
// and may hold quotes or backslashes, so it must be escaped.
// buf must be sizeof s_report. No lock needed (touches only buf).
void build_report(char* buf, const char* state, const char* version, int progress,
                  const char* reason, int retry = -1)
{
    cJSON* o = cJSON_CreateObject();
    if (!o) {
        snprintf(buf, sizeof s_report, "{\"state\":\"%s\",\"fw\":\"%s\"}", state, running_version());
        return;
    }
    cJSON_AddStringToObject(o, "state", state);
    cJSON_AddStringToObject(o, "version", version ? version : "");
    cJSON_AddStringToObject(o, "fw", running_version());
    if (progress >= 0) cJSON_AddNumberToObject(o, "progress", progress);
    if (retry >= 1 && retry <= MAX_RETRIES) {
        cJSON_AddNumberToObject(o, "retry", retry);
        cJSON_AddNumberToObject(o, "retryInSec", RETRY_PAUSE_MS[retry - 1] / 1000);
    }
    if (reason && reason[0]) cJSON_AddStringToObject(o, "reason", reason);
    bool ok = cJSON_PrintPreallocated(o, buf, sizeof s_report, false);
    cJSON_Delete(o);
    if (!ok) {                                   // too long: keep the essentials
        snprintf(buf, sizeof s_report, "{\"state\":\"%s\",\"fw\":\"%s\",\"reason\":\"report too long\"}",
                 state, running_version());       // both are ours: no escaping needed
    }
}

// Caller holds s_lock. A report that goes with a state change is stored
// in the SAME lock hold as the change: whoever changes the state last
// also reports last, so an older update can never overwrite the status
// of a newer one (PR #39 review).
void store_report_locked(const char* buf)
{
    memcpy(s_report, buf, sizeof s_report);
    s_report_due = true;
}

// Caller holds s_lock. An update is "active" from the request until it
// installs or fails: its WAITING/DOWNLOADING/REBOOTING is what ota/state shows.
bool update_active_locked()
{
    return s_state == ota::State::Waiting || s_state == ota::State::Downloading ||
           s_state == ota::State::Rebooting;
}

// Reports that do not change the state (progress, boot checks)
void report(const char* state, const char* version, int progress, const char* reason, int retry = -1)
{
    char buf[sizeof s_report];                   // on the caller's stack: report() runs on several tasks
    build_report(buf, state, version, progress, reason, retry);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    store_report_locked(buf);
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

// Leave "update running" mode (tasks allowed again, BLE back on)
void release()
{
    net_bus::set_ota_busy(false);
    net_bus::set_ota_progress(0);
    ble_scan::inhibit(false);
}

// Both failure paths below run while the state is still Downloading, so
// s_target and s_retries are stable until they change the state: request()
// refuses everything while Downloading. The state change hands the OTA
// over to request(), so, in this order:
//   1. release()  : cart back to normal BEFORE a new download can start
//                   (afterwards it would undo the new download's busy flag
//                   and BLE pause)
//   2. build the report (s_target still stable)
//   3. under the lock: change the state AND store the report, together.
//      A newer request can only report after this, so its WAITING is
//      never overwritten by this older FAILED/WAITING.
void finish_failed(const char* reason)
{
    release();
    char target[sizeof s_target];
    memcpy(target, s_target, sizeof target);    // stable: still Downloading
    ESP_LOGE(TAG, "Update to %s FAILED: %s", target, reason);
    char buf[sizeof s_report];
    build_report(buf, "FAILED", target, -1, reason);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = ota::State::Failed;
    store_report_locked(buf);
    xSemaphoreGive(s_lock);
}

// Network trouble: try again later (up to MAX_RETRIES), then give up.
void failed_try_again(const char* reason)
{
    if (s_retries >= MAX_RETRIES) {
        char why[128];
        snprintf(why, sizeof why, "%.90s (after %d retries)", reason, MAX_RETRIES);
        finish_failed(why);
        return;
    }
    release();                                   // cart usable while waiting
    char target[sizeof s_target];
    memcpy(target, s_target, sizeof target);    // stable: still Downloading
    int retry = s_retries + 1;
    uint32_t wait_ms = RETRY_PAUSE_MS[retry - 1];
    ESP_LOGW(TAG, "Update to %s: %s -> retry %d/%d in %lu s", target, reason,
             retry, MAX_RETRIES, (unsigned long)(wait_ms / 1000));
    char buf[sizeof s_report];
    build_report(buf, "WAITING", target, -1, reason, retry);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_retries = retry;
    s_wait_ms = wait_ms;
    s_wait_since = clock_ms::now();
    s_state = ota::State::Waiting;
    store_report_locked(buf);
    xSemaphoreGive(s_lock);
}

// Log the IPv4 address(es) a host name resolves to (diagnosis only)
void log_resolved(const char* host)
{
    if (!host[0]) return;
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host, nullptr, &hints, &res) != 0 || !res) {
        ESP_LOGW(TAG, "  DNS: %s does not resolve", host);
        return;
    }
    for (addrinfo* a = res; a; a = a->ai_next) {
        char ip[16];
        inet_ntoa_r(reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr, ip, sizeof ip);
        ESP_LOGW(TAG, "  DNS: %s -> %s", host, ip);
    }
    freeaddrinfo(res);
}

void host_from_url(const char* url, char* out, size_t len)
{
    const char* p = strstr(url, "://");
    p = p ? p + 3 : url;
    size_t n = strcspn(p, "/:?");
    if (n >= len) n = len - 1;
    memcpy(out, p, n);
    out[n] = 0;
}

// HTTP events: which server we talk to, and what it answered
esp_err_t on_http(esp_http_client_event_t* e)
{
    switch (e->event_id) {
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGI(TAG, "  connected to %s", s_host);
            break;
        case HTTP_EVENT_ON_HEADER:
            if (e->header_key && e->header_value && strcasecmp(e->header_key, "Location") == 0) {
                host_from_url(e->header_value, s_host, sizeof s_host);
                ESP_LOGI(TAG, "  redirected to %s", s_host);
            }
            break;
        case HTTP_EVENT_ON_HEADERS_COMPLETE:
            s_http_status = esp_http_client_get_status_code(e->client);
            break;
        default:
            break;
    }
    return ESP_OK;
}

// ---------------------------------------------------------
// SECTION: Download + install (own task: it blocks on the network)
// ---------------------------------------------------------
void ota_task(void*)
{
    ESP_LOGI(TAG, "Downloading %s from %s%s", s_target, s_url, s_retries ? " (retry)" : "");
    report("DOWNLOADING", s_target, 0, nullptr);
    host_from_url(s_url, s_host, sizeof s_host);
    s_http_status = 0;

    esp_http_client_config_t http = {};
    http.url = s_url;
    http.crt_bundle_attach = esp_crt_bundle_attach;     // GitHub's certificate chain
    http.timeout_ms = 15000;
    http.buffer_size = 8192;                            // GitHub headers have ~4 KB lines
    http.buffer_size_tx = 2048;                         // redirect links are ~1 KB
    http.keep_alive_enable = true;
    http.max_redirection_count = 5;
    http.addr_type = HTTP_ADDR_TYPE_INET;               // IPv4 only (no IPv6 attempts)
    http.event_handler = on_http;

    esp_https_ota_config_t cfg = {};
    cfg.http_config = &http;
    cfg.buffer_caps = MALLOC_CAP_SPIRAM;                // 8 KB write buffer in PSRAM, not RAM

    esp_https_ota_handle_t h = nullptr;
    esp_err_t err = esp_https_ota_begin(&cfg, &h);
    if (err != ESP_OK) {
        char why[128];
        if (s_http_status >= 400 && s_http_status < 500) {
            snprintf(why, sizeof why, "file not found on %.60s (HTTP %d)", s_host, s_http_status);
            finish_failed(why);                         // wrong link: retrying won't help
        } else {
            if (s_http_status >= 500) snprintf(why, sizeof why, "server error %d from %.60s", s_http_status, s_host);
            else                      snprintf(why, sizeof why, "no answer from %.60s", s_host);
            log_resolved(s_host);
            failed_try_again(why);
        }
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
            ESP_LOGI(TAG, "Downloading %s: %d%%", s_target, pct / 25 * 25);
            report("DOWNLOADING", s_target, pct / 25 * 25, nullptr);
        }
    }
    s_last_reported_pct = -1;

    bool complete = err == ESP_OK && esp_https_ota_is_complete_data_received(h);
    if (complete) {
        err = esp_https_ota_finish(h);          // checks the image AND its signature
    } else {
        esp_https_ota_abort(h);
        if (err == ESP_OK) err = ESP_FAIL;
    }

    if (err != ESP_OK) {
        if (err == ESP_ERR_OTA_VALIDATE_FAILED)
            finish_failed("image rejected (not signed with the team key, or damaged)");
        else if (!complete)
            failed_try_again("download interrupted");   // connection dropped half way
        else
            finish_failed(esp_err_to_name(err));
        vTaskDelete(nullptr);
        return;
    }

    net_bus::set_ota_progress(100);
    nvs_target(s_target);
    ESP_LOGI(TAG, "Update to %s installed and signature OK: restarting", s_target);
    {
        char buf[sizeof s_report];
        build_report(buf, "REBOOTING", s_target, 100, nullptr);
        xSemaphoreTake(s_lock, portMAX_DELAY);  // state + its report together
        s_state = ota::State::Rebooting;
        store_report_locked(buf);
        xSemaphoreGive(s_lock);
    }

    // Clean goodbye: the REBOOTING report goes out, then the cart says
    // {"online":false,"reason":"update"} and disconnects properly (so the
    // broker does not fire the Last Will 30-45 s later).
    uint32_t t0 = clock_ms::now();
    while (!mqtt_link::goodbye_done() && mqtt_link::connected() &&
           !clock_ms::elapsed(t0, GOODBYE_WAIT_MS))
        vTaskDelay(pdMS_TO_TICKS(50));
    vTaskDelay(pdMS_TO_TICKS(300));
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
    // ota/state (retained) shows the update in progress. A request that
    // is refused, or answered ALREADY, while an update is active must not
    // replace that status, or the active update would look failed/done
    // (PR #39 review). It is then only logged, and the caller still gets
    // the reason (console prints it). The check and the store are one
    // step under s_lock, like every other report.
    auto publish_unless_active = [](const char* buf) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        bool active = update_active_locked();
        if (!active) store_report_locked(buf);
        xSemaphoreGive(s_lock);
        return !active;
    };
    auto refuse = [&](const char* r) {
        snprintf(why, why_len, "%s", r);
        char buf[sizeof s_report];
        build_report(buf, "FAILED", version ? version : "", -1, r);
        bool published = publish_unless_active(buf);
        ESP_LOGW(TAG, "Update request refused: %s%s", r,
                 published ? "" : " (not published: an update is active)");
        return false;
    };
    if (!version || !version[0] || strlen(version) >= sizeof s_target) return refuse("bad version");
    if (!url || strlen(url) >= sizeof s_url) return refuse("bad url");
    if (strncmp(url, ota_config::URL_PREFIX, strlen(ota_config::URL_PREFIX)) != 0)
        return refuse("url not allowed (only the PackCheck firmware releases)");
    // Check and take over in one step (see s_lock): update() cannot
    // start a download between the check and the new target/URL, and the
    // report is stored with the decision (see store_report_locked()).
    char waiting[sizeof s_report], already_buf[sizeof s_report];
    build_report(waiting, "WAITING", version, -1, nullptr);
    build_report(already_buf, "ALREADY", version, -1, nullptr);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    State now = s_state;
    bool busy = now == State::Downloading || now == State::Rebooting;
    bool already = !busy && strcmp(version, running_version()) == 0;
    bool active = update_active_locked();     // e.g. Waiting for another version
    if (!busy && !already) {
        snprintf(s_target, sizeof s_target, "%s", version);
        snprintf(s_url, sizeof s_url, "%s", url);
        s_last_reported_pct = -1;
        s_retries = 0;                          // a new request starts with a fresh set of retries
        s_wait_ms = 0;
        s_state = State::Waiting;
        store_report_locked(waiting);
    } else if (already && !active) {
        store_report_locked(already_buf);
    }
    xSemaphoreGive(s_lock);
    if (busy) return refuse("an update is already running");   // logged only (active)
    if (already) {
        snprintf(why, why_len, "already on %s", version);
        ESP_LOGI(TAG, "Already running %s: nothing to do%s", version,
                 active ? " (not published: an update is active)" : "");
        return true;
    }
    ESP_LOGI(TAG, "Update to %s scheduled: starts when the cart is idle and parked", version);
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
    if (s_wait_ms && !clock_ms::elapsed(s_wait_since, s_wait_ms)) return;   // retry pause
    // Start only when the internet really works (MQTT up), not just Wi-Fi:
    // right after a router restart Wi-Fi is back before DNS/internet.
    if (!net_bus::app_idle() || !wifi::connected() || !mqtt_link::connected()) return;
    if (battery::volts() > 0 && battery::percent() < MIN_BATTERY_PCT) return;

    // Waiting -> Downloading in one step with request() (see s_lock)
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool start = s_state == State::Waiting;
    if (start) s_state = State::Downloading;
    xSemaphoreGive(s_lock);
    if (!start) return;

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
int retries()          { return s_retries; }

uint32_t retry_in_s()
{
    if (s_state != State::Waiting || !s_wait_ms) return 0;
    uint32_t gone = clock_ms::now() - s_wait_since;
    return gone >= s_wait_ms ? 0 : (s_wait_ms - gone) / 1000;
}

bool report_due()      { return s_report_due; }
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

/* =========================================================
 * Module  : wifi (net)
 * Purpose : See wifi.h.
 * ========================================================= */
#include "net/wifi.h"
#include "net/setup_portal.h"
#include "core/clock.h"

#include <atomic>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_log.h"

static const char* TAG = "wifi";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t BACKOFF_MS[]      = { 0, 500, 1000, 2000, 5000 };
constexpr int      ROAM_RSSI_DBM     = -75;      // start looking for a better AP
constexpr int      ROAM_MIN_GAIN_DB  = 10;       // move only if this much better
constexpr uint32_t ROAM_SCAN_GAP_MS  = 30000;    // at most one roam scan per 30 s
constexpr uint32_t SETUP_TIMEOUT_MS  = 5 * 60 * 1000;
constexpr uint32_t RSSI_POLL_MS      = 2000;
constexpr const char* AP_PASSWORD    = "packcheck";   // setup hotspot (shown on screen)
constexpr const char* COUNTRY        = "IN";          // channels 1-13
constexpr const char* NVS_NS         = "wifi_cfg";
constexpr int      MAX_SCAN          = 20;
constexpr int      PASSWORD_FAILS    = 3;        // handshake failures in a row = wrong password

// ---------------------------------------------------------
// SECTION: Events from the Wi-Fi driver -> NET task
// ---------------------------------------------------------
enum class Ev : uint8_t { StaStart, Disconnected, GotIp, RssiLow, ScanDone };
struct Msg { Ev ev; uint8_t reason; };
QueueHandle_t s_q = nullptr;

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
std::atomic<wifi::Status> s_status{wifi::Status::NoCredentials};
std::atomic<int>  s_rssi{0};
std::atomic<bool> s_req_setup{false};
std::atomic<bool> s_req_cancel{false};
std::atomic<bool> s_password_bad{false};
int s_handshake_fails = 0;

char s_ssid[33] = {};
char s_pass[65] = {};
char s_ap_name[24] = "PackCheck";

esp_netif_t* s_sta = nullptr;
int      s_backoff = 0;            // index into BACKOFF_MS
bool     s_retry_pending = false;
uint32_t s_retry_at = 0;
bool     s_roam_scanning = false;
bool     s_roam_disconnect = false;
uint32_t s_last_roam_scan = 0;
uint32_t s_rearm_at = 0;           // 0 = RSSI-low trigger armed
uint32_t s_last_rssi_poll = 0;
uint32_t s_setup_since = 0;
wifi_ap_record_t s_scan[MAX_SCAN];

void set_status(wifi::Status st)
{
    wifi::Status old = s_status.exchange(st);
    if (old != st) ESP_LOGI(TAG, "%s -> %s", wifi::name(old), wifi::name(st));
}

// Reasons that mean "the router did not accept the password".
bool is_password_reason(uint8_t r)
{
    return r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_HANDSHAKE_TIMEOUT ||
           r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_MIC_FAILURE;
}

const char* reason_text(uint8_t r)
{
    if (is_password_reason(r)) return "wrong password?";
    switch (r) {
        case WIFI_REASON_BEACON_TIMEOUT:  return "AP out of range";
        case WIFI_REASON_NO_AP_FOUND:     return "network not found (5 GHz only? out of range?)";
        case WIFI_REASON_ASSOC_LEAVE:     return "left on purpose";
        case WIFI_REASON_AUTH_EXPIRE:     return "router did not answer";
        default:                          return "other";
    }
}

void on_event(void*, esp_event_base_t base, int32_t id, void* data)
{
    Msg m = {};
    if (base == WIFI_EVENT) {
        switch (id) {
            case WIFI_EVENT_STA_START:        m.ev = Ev::StaStart; break;
            case WIFI_EVENT_STA_DISCONNECTED:
                m.ev = Ev::Disconnected;
                m.reason = static_cast<wifi_event_sta_disconnected_t*>(data)->reason;
                break;
            case WIFI_EVENT_STA_BSS_RSSI_LOW: m.ev = Ev::RssiLow;  break;
            case WIFI_EVENT_SCAN_DONE:        m.ev = Ev::ScanDone; break;
            default: return;
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        m.ev = Ev::GotIp;
    } else {
        return;
    }
    xQueueSend(s_q, &m, 0);
}

// ---------------------------------------------------------
// SECTION: Saved network (NVS)
// ---------------------------------------------------------
bool load_credentials()
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t a = sizeof s_ssid, b = sizeof s_pass;
    bool ok = nvs_get_str(h, "ssid", s_ssid, &a) == ESP_OK &&
              nvs_get_str(h, "pass", s_pass, &b) == ESP_OK && s_ssid[0];
    nvs_close(h);
    if (!ok) s_ssid[0] = s_pass[0] = 0;
    return ok;
}

bool save_credentials(const char* ssid, const char* pass)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_str(h, "ssid", ssid);
    if (e == ESP_OK) e = nvs_set_str(h, "pass", pass);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) { ESP_LOGE(TAG, "Saving network failed: %s", esp_err_to_name(e)); return false; }
    snprintf(s_ssid, sizeof s_ssid, "%s", ssid);
    snprintf(s_pass, sizeof s_pass, "%s", pass);
    return true;
}

bool have_credentials() { return s_ssid[0] != 0; }

// ---------------------------------------------------------
// SECTION: Station (normal operation)
// ---------------------------------------------------------
void apply_sta_config()
{
    wifi_config_t c = {};
    memcpy(c.sta.ssid, s_ssid, strlen(s_ssid));
    memcpy(c.sta.password, s_pass, strlen(s_pass));
    c.sta.scan_method        = WIFI_ALL_CHANNEL_SCAN;          // see all APs
    c.sta.sort_method        = WIFI_CONNECT_AP_BY_SIGNAL;      // join the strongest
    c.sta.threshold.authmode = s_pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    c.sta.pmf_cfg.required   = false;
    c.sta.rm_enabled         = 1;                              // 802.11k
    c.sta.btm_enabled        = 1;                              // 802.11v
    c.sta.failure_retry_cnt  = 0;      // we retry ourselves: every failure gets its real reason
    esp_wifi_set_config(WIFI_IF_STA, &c);
}

void connect_now()
{
    s_retry_pending = false;
    if (!have_credentials()) { set_status(wifi::Status::NoCredentials); return; }
    set_status(wifi::Status::Connecting);
    esp_err_t e = esp_wifi_connect();
    if (e != ESP_OK && e != ESP_ERR_WIFI_CONN) ESP_LOGW(TAG, "connect: %s", esp_err_to_name(e));
}

void schedule_retry()
{
    uint32_t wait = BACKOFF_MS[s_backoff];
    s_backoff = std::min<int>(s_backoff + 1, sizeof BACKOFF_MS / sizeof BACKOFF_MS[0] - 1);
    s_retry_at = clock_ms::now() + wait;
    s_retry_pending = true;
}

void log_connection()
{
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return;
    s_rssi = ap.rssi;
    esp_netif_ip_info_t ip = {};
    esp_netif_get_ip_info(s_sta, &ip);
    ESP_LOGI(TAG, "CONNECTED to \"%s\" AP " MACSTR " ch %d, %d dBm, IP " IPSTR,
             s_ssid, MAC2STR(ap.bssid), ap.primary, ap.rssi, IP2STR(&ip.ip));
}

// ---------------------------------------------------------
// SECTION: Roaming (move to a clearly better AP)
// ---------------------------------------------------------
void start_roam_scan()
{
    wifi_scan_config_t sc = {};
    sc.ssid = reinterpret_cast<uint8_t*>(s_ssid);
    if (esp_wifi_scan_start(&sc, false) == ESP_OK) {
        s_roam_scanning = true;
        s_last_roam_scan = clock_ms::now();
        ESP_LOGI(TAG, "Weak signal (%d dBm): looking for a better AP", s_rssi.load());
    }
}

void finish_roam_scan()
{
    s_roam_scanning = false;
    uint16_t n = MAX_SCAN;
    if (esp_wifi_scan_get_ap_records(&n, s_scan) != ESP_OK) n = 0;

    wifi_ap_record_t cur;
    if (esp_wifi_sta_get_ap_info(&cur) != ESP_OK) return;
    const wifi_ap_record_t* best = nullptr;
    for (int i = 0; i < n; i++) {
        if (strcmp(reinterpret_cast<const char*>(s_scan[i].ssid), s_ssid) != 0) continue;
        if (!best || s_scan[i].rssi > best->rssi) best = &s_scan[i];
    }
    if (best && memcmp(best->bssid, cur.bssid, 6) != 0 && best->rssi >= cur.rssi + ROAM_MIN_GAIN_DB) {
        ESP_LOGI(TAG, "ROAMING: " MACSTR " %d dBm -> " MACSTR " %d dBm",
                 MAC2STR(cur.bssid), cur.rssi, MAC2STR(best->bssid), best->rssi);
        s_roam_disconnect = true;
        esp_wifi_disconnect();          // reconnect picks the strongest
    } else {
        ESP_LOGI(TAG, "No clearly better AP (current %d dBm)", cur.rssi);
    }
    s_rearm_at = s_last_roam_scan + ROAM_SCAN_GAP_MS;
}

// ---------------------------------------------------------
// SECTION: Setup hotspot
// ---------------------------------------------------------
void setup_start()
{
    ESP_LOGI(TAG, "SETUP: hotspot \"%s\" password \"%s\", page http://192.168.4.1",
             s_ap_name, AP_PASSWORD);
    set_status(wifi::Status::Setup);
    s_retry_pending = false;
    s_roam_scanning = false;
    esp_wifi_disconnect();
    esp_wifi_set_mode(WIFI_MODE_APSTA);

    wifi_config_t ap = {};
    memcpy(ap.ap.ssid, s_ap_name, strlen(s_ap_name));
    ap.ap.ssid_len       = strlen(s_ap_name);
    memcpy(ap.ap.password, AP_PASSWORD, strlen(AP_PASSWORD));
    ap.ap.channel        = 6;
    ap.ap.authmode       = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 2;
    esp_wifi_set_config(WIFI_IF_AP, &ap);

    // Networks around, for the page's list (blocking ~2 s, NET task only)
    wifi_scan_config_t sc = {};
    uint16_t n = 0;
    if (esp_wifi_scan_start(&sc, true) == ESP_OK) {
        n = MAX_SCAN;
        if (esp_wifi_scan_get_ap_records(&n, s_scan) != ESP_OK) n = 0;
    }
    portal::Network list[portal::MAX_NETWORKS];
    int count = 0;
    for (int i = 0; i < n && count < portal::MAX_NETWORKS; i++) {      // sorted by signal
        const char* ss = reinterpret_cast<const char*>(s_scan[i].ssid);
        if (!ss[0]) continue;                                           // hidden
        bool dup = false;
        for (int k = 0; k < count; k++) dup |= strcmp(list[k].ssid, ss) == 0;
        if (dup) continue;
        snprintf(list[count].ssid, sizeof list[count].ssid, "%s", ss);
        list[count].rssi   = s_scan[i].rssi;
        list[count].secure = s_scan[i].authmode != WIFI_AUTH_OPEN;
        count++;
    }
    ESP_LOGI(TAG, "SETUP: %d networks found", count);
    portal::start(s_ap_name, list, count);
    s_setup_since = clock_ms::now();
}

void setup_stop(const char* why)
{
    s_handshake_fails = 0;
    s_password_bad = false;
    ESP_LOGI(TAG, "SETUP finished (%s)", why);
    portal::stop();
    esp_wifi_set_mode(WIFI_MODE_STA);
    if (have_credentials()) apply_sta_config();
    s_backoff = 0;
    connect_now();
}

} // namespace

namespace wifi {

// ---------------------------------------------------------
// SECTION: Start-up (NET task)
// ---------------------------------------------------------
bool init()
{
    s_q = xQueueCreate(16, sizeof(Msg));
    if (!s_q) return false;

    ESP_ERROR_CHECK(esp_netif_init());
    esp_err_t e = esp_event_loop_create_default();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) ESP_ERROR_CHECK(e);
    s_sta = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_set_country_code(COUNTRY, true);

    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr, nullptr);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr, nullptr);

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(s_ap_name, sizeof s_ap_name, "PackCheck-%02X%02X", mac[4], mac[5]);
    char host[24];
    snprintf(host, sizeof host, "packcheck-%02x%02x", mac[4], mac[5]);
    esp_netif_set_hostname(s_sta, host);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    if (load_credentials()) {
        ESP_LOGI(TAG, "Saved network: \"%s\"", s_ssid);
        apply_sta_config();
        set_status(Status::Connecting);
    } else {
        ESP_LOGW(TAG, "No Wi-Fi saved: hold WIFI_SETUP while powering on to set it up");
        set_status(Status::NoCredentials);
    }
    ESP_ERROR_CHECK(esp_wifi_start());      // -> StaStart -> connect
    return true;
}

// ---------------------------------------------------------
// SECTION: Main work (NET task, every ~50 ms)
// ---------------------------------------------------------
void update()
{
    uint32_t now = clock_ms::now();
    bool in_setup = s_status == Status::Setup;

    // Requests from the app task
    if (s_req_setup.exchange(false) && !in_setup) { setup_start(); return; }
    if (s_req_cancel.exchange(false) && in_setup) { setup_stop("cancelled"); return; }

    // Events from the driver
    Msg m;
    while (xQueueReceive(s_q, &m, 0) == pdTRUE) {
        in_setup = s_status == Status::Setup;
        switch (m.ev) {
            case Ev::StaStart:
                if (!in_setup) connect_now();
                break;

            case Ev::Disconnected:
                s_rssi = 0;
                s_roam_scanning = false;
                if (in_setup || !have_credentials()) break;
                if (s_roam_disconnect) {
                    s_roam_disconnect = false;
                    s_backoff = 0;
                } else if (s_status == Status::Connected) {
                    ESP_LOGW(TAG, "DISCONNECTED (%s, reason %d): reconnecting now",
                             reason_text(m.reason), m.reason);
                    s_backoff = 0;
                } else {
                    ESP_LOGW(TAG, "Connect failed (%s, reason %d), retry in %lu ms",
                             reason_text(m.reason), m.reason,
                             (unsigned long)BACKOFF_MS[s_backoff]);
                }
                if (is_password_reason(m.reason)) {
                    if (++s_handshake_fails == PASSWORD_FAILS) {
                        s_password_bad = true;
                        ESP_LOGE(TAG, "Router keeps refusing the password for \"%s\": run Wi-Fi setup "
                                      "again (hold WIFI_SETUP while powering on)", s_ssid);
                    }
                } else if (m.reason != WIFI_REASON_AUTH_EXPIRE) {
                    s_handshake_fails = 0;      // other problem (range etc.): not the password
                }
                set_status(Status::Connecting);
                schedule_retry();
                break;

            case Ev::GotIp:
                s_handshake_fails = 0;
                s_password_bad = false;
                s_backoff = 0;
                set_status(Status::Connected);
                log_connection();
                s_rearm_at = 0;
                esp_wifi_set_rssi_threshold(ROAM_RSSI_DBM);
                break;

            case Ev::RssiLow:
                if (s_status != Status::Connected || s_roam_scanning) break;
                if (clock_ms::elapsed(s_last_roam_scan, ROAM_SCAN_GAP_MS) || s_last_roam_scan == 0) {
                    start_roam_scan();
                } else {
                    s_rearm_at = s_last_roam_scan + ROAM_SCAN_GAP_MS;
                }
                break;

            case Ev::ScanDone:
                if (s_roam_scanning) finish_roam_scan();
                break;
        }
    }

    // Scheduled reconnect
    if (s_retry_pending && (int32_t)(now - s_retry_at) >= 0) connect_now();

    // Roaming trigger re-arm (one scan per ROAM_SCAN_GAP_MS at most)
    if (s_rearm_at && (int32_t)(now - s_rearm_at) >= 0 && s_status == Status::Connected) {
        s_rearm_at = 0;
        esp_wifi_set_rssi_threshold(ROAM_RSSI_DBM);
    }

    // Signal strength for the status bar / diagnostics
    if (s_status == Status::Connected && clock_ms::elapsed(s_last_rssi_poll, RSSI_POLL_MS)) {
        s_last_rssi_poll = now;
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) s_rssi = ap.rssi;
    }

    // Setup: page saved a network, or timeout
    if (s_status == Status::Setup) {
        char ssid[33], pass[65];
        if (portal::take_saved(ssid, sizeof ssid, pass, sizeof pass)) {
            if (save_credentials(ssid, pass)) {
                ESP_LOGI(TAG, "SETUP: network \"%s\" saved", ssid);
                vTaskDelay(pdMS_TO_TICKS(1500));    // let the phone receive the reply
                setup_stop("network saved");
            }
        } else if (clock_ms::elapsed(s_setup_since, SETUP_TIMEOUT_MS)) {
            setup_stop("timeout, 5 min");
        }
    }
}

// ---------------------------------------------------------
// SECTION: Queries / requests (any task)
// ---------------------------------------------------------
Status status()     { return s_status; }
bool   connected()  { return s_status == Status::Connected; }
bool   password_rejected() { return s_password_bad; }
int    rssi()       { return s_rssi; }

void request_setup() { s_req_setup = true; }
void cancel_setup()  { s_req_cancel = true; }

const char* setup_ap_name()     { return s_ap_name; }
const char* setup_ap_password() { return AP_PASSWORD; }

const char* name(Status s)
{
    switch (s) {
        case Status::NoCredentials: return "NO_CREDENTIALS";
        case Status::Connecting:    return "CONNECTING";
        case Status::Connected:     return "CONNECTED";
        case Status::Setup:         return "SETUP";
    }
    return "?";
}

} // namespace wifi

/* =========================================================
 * Module  : ble_scan (service)
 * Purpose : See ble_scan.h.
 * ========================================================= */
#include "services/ble_scan.h"
#include "services/beacons.h"
#include "core/clock.h"
#include "logic/top_n.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"

static const char* TAG = "ble";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr int      TABLE_SIZE  = 48;      // devices tracked (oldest evicted)
constexpr int      RING        = 40;      // packet times kept per device (10+/s over 3 s)
constexpr float    EMA_ALPHA   = 0.3f;    // RSSI smoothing (higher = faster)
constexpr uint32_t EMA_RESET_MS = 5000;   // not heard this long: restart smoothing
constexpr uint16_t SCAN_ITVL   = 80;      // 50 ms   (units of 0.625 ms)
constexpr uint16_t SCAN_WINDOW = 80;      // listen the whole time while on (Wi-Fi still gets
                                          // its share through the coexistence scheduler)

// ---------------------------------------------------------
// SECTION: Table
// ---------------------------------------------------------
struct Dev {
    bool     used;
    uint8_t  mac[6];
    ble_scan::Kind kind;
    int      floor;
    char     name[17];
    float    ema;
    int      last_rssi;
    uint32_t last_ms;
    uint32_t times[RING];
    uint8_t  head;
    int      battery;
};

Dev               s_dev[TABLE_SIZE];
SemaphoreHandle_t s_lock = nullptr;
std::atomic<bool>     s_running{false};
std::atomic<bool>     s_synced{false};      // BLE stack ready
std::atomic<bool>     s_wanted{true};
std::atomic<bool>     s_forced{false};
std::atomic<bool>     s_inhibit{false};
SemaphoreHandle_t     s_ctl = nullptr;      // serialises start/stop
std::atomic<uint32_t> s_packets{0};

Dev* slot_for(const uint8_t mac[6], uint32_t now)
{
    Dev* oldest = &s_dev[0];
    for (auto& d : s_dev) {
        if (d.used && memcmp(d.mac, mac, 6) == 0) return &d;
        if (!d.used) { oldest = &d; break; }
        if (now - d.last_ms > now - oldest->last_ms) oldest = &d;
    }
    memset(oldest, 0, sizeof *oldest);
    oldest->used = true;
    memcpy(oldest->mac, mac, 6);
    oldest->floor = -1;
    oldest->battery = -1;
    return oldest;
}

// ---------------------------------------------------------
// SECTION: Advertisement parsing
// ---------------------------------------------------------
struct Parsed {
    bool ibeacon_ours = false;
    int  major = -1;
    char name[17] = "";
    int  battery = -1;
};

void parse(const uint8_t* p, int len, Parsed& out)
{
    int i = 0;
    while (i < len) {
        int l = p[i];
        if (l == 0 || i + 1 + l > len) break;
        uint8_t type = p[i + 1];
        const uint8_t* d = p + i + 2;
        int dl = l - 1;
        if (type == 0xFF && dl >= 25 && d[0] == 0x4C && d[1] == 0x00 && d[2] == 0x02 && d[3] == 0x15) {
            // Apple iBeacon: UUID(16) Major(2, big-endian) Minor(2) TxPower(1)
            if (memcmp(d + 4, beacons::PACKCHECK_UUID, 16) == 0) {
                out.ibeacon_ours = true;
                out.major = (d[20] << 8) | d[21];
            }
        } else if (type == 0x09 || type == 0x08) {                 // name
            int n = std::min(dl, 16);
            memcpy(out.name, d, n);
            out.name[n] = 0;
        } else if (type == 0x16 && dl >= 3 && d[0] == 0x0F && d[1] == 0x18) {
            out.battery = d[2];                                     // Battery Service data
        }
        i += 1 + l;
    }
}

int on_gap_event(struct ble_gap_event* ev, void*)
{
    if (ev->type == BLE_GAP_EVENT_DISC_COMPLETE) {
        ESP_LOGW(TAG, "Scan stopped (reason %d)", ev->disc_complete.reason);
        s_running = false;
        return 0;
    }
    if (ev->type != BLE_GAP_EVENT_DISC) return 0;

    const auto& d = ev->disc;
    s_packets++;
    uint8_t mac[6];
    for (int i = 0; i < 6; i++) mac[i] = d.addr.val[5 - i];   // printed order

    Parsed p;
    parse(d.data, d.length_data, p);

    ble_scan::Kind kind = ble_scan::Kind::Other;
    int floor = -1;
    if (p.ibeacon_ours && p.major <= beacons::MAX_FLOOR) {
        kind = ble_scan::Kind::IBeacon;
        floor = p.major;
    } else if ((floor = beacons::lookup(mac)) >= 0) {
        kind = ble_scan::Kind::Registered;
    }

    uint32_t now = clock_ms::now();
    xSemaphoreTake(s_lock, portMAX_DELAY);
    Dev* v = slot_for(mac, now);
    if (v->last_ms == 0 || now - v->last_ms > EMA_RESET_MS) v->ema = d.rssi;
    else v->ema += EMA_ALPHA * (d.rssi - v->ema);
    v->last_rssi = d.rssi;
    v->last_ms = now ? now : 1;
    v->times[v->head] = v->last_ms;
    v->head = (v->head + 1) % RING;
    v->kind = kind;
    v->floor = floor;
    if (p.name[0]) memcpy(v->name, p.name, sizeof v->name);
    if (p.battery >= 0) v->battery = p.battery;
    xSemaphoreGive(s_lock);
    return 0;
}

// ---------------------------------------------------------
// SECTION: NimBLE host
// ---------------------------------------------------------
void start_scan()
{
    uint8_t own;
    if (ble_hs_id_infer_auto(0, &own) != 0) own = BLE_OWN_ADDR_PUBLIC;
    ble_gap_disc_params p = {};
    p.itvl = SCAN_ITVL;
    p.window = SCAN_WINDOW;
    p.passive = 1;                 // listen only, never send scan requests
    p.filter_duplicates = 0;       // we need every packet (signal strength over time)
    int rc = ble_gap_disc(own, BLE_HS_FOREVER, &p, on_gap_event, nullptr);
    if (rc == 0 || rc == BLE_HS_EALREADY) s_running = true;
    else ESP_LOGE(TAG, "Scan start failed (rc=%d)", rc);
}

// Start or stop to match wanted/forced (any task)
void apply()
{
    if (!s_synced || !s_ctl) return;
    xSemaphoreTake(s_ctl, portMAX_DELAY);
    bool want = (s_wanted || s_forced) && !s_inhibit;
    if (want && !s_running) start_scan();
    else if (!want && s_running) {
        ble_gap_disc_cancel();
        s_running = false;
    }
    xSemaphoreGive(s_ctl);
}

void on_sync()
{
    s_synced = true;
    ESP_LOGI(TAG, "Ready (passive scan, listening 100%% while on)");
    apply();
}
void on_reset(int reason) { s_running = false; s_synced = false; ESP_LOGW(TAG, "BLE stack reset (reason %d)", reason); }

void host_task(void*)
{
    nimble_port_run();             // returns only when the stack is stopped
    nimble_port_freertos_deinit();
}

} // namespace

namespace ble_scan {

bool start()
{
    s_lock = xSemaphoreCreateMutex();
    s_ctl  = xSemaphoreCreateMutex();
    if (!s_lock || !s_ctl) return false;
    esp_log_level_set("NimBLE", ESP_LOG_ERROR);   // hide the harmless "persist IRK" warning
    esp_err_t e = nimble_port_init();
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "BLE init failed: %s", esp_err_to_name(e));
        return false;
    }
    ble_hs_cfg.sync_cb  = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    nimble_port_freertos_init(host_task);
    return true;
}

bool     running() { return s_running; }

// Called 4x per second; apply() also restarts a scan the stack ended by itself
void set_wanted(bool on)
{
    s_wanted = on;
    apply();
}

void force(bool on)
{
    s_forced = on;
    apply();
}

void inhibit(bool on)
{
    s_inhibit = on;
    apply();
}
uint32_t packets() { return s_packets; }

int snapshot(Seen* out, int max, uint32_t max_age_ms, uint32_t window_ms, bool ours_only)
{
    if (!s_lock) return 0;          // BLE not started (yet): nothing heard
    uint32_t now = clock_ms::now();
    // Every candidate is offered; TopN keeps the strongest 'max'
    // (stopping at 'max' would keep the first ones in table order).
    logic::TopN<Seen> top(out, max);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (const auto& d : s_dev) {
        if (!d.used || now - d.last_ms > max_age_ms) continue;
        if (ours_only && d.kind == Kind::Other) continue;
        Seen s;
        memcpy(s.mac, d.mac, 6);
        s.kind = d.kind;
        s.floor = d.floor;
        memcpy(s.name, d.name, sizeof s.name);
        s.rssi = (int)(d.ema < 0 ? d.ema - 0.5f : d.ema + 0.5f);
        s.last_rssi = d.last_rssi;
        s.age_ms = now - d.last_ms;
        s.hits = 0;
        for (uint32_t t : d.times)
            if (t && now - t <= window_ms) s.hits++;
        s.battery = d.battery;
        top.offer(s);
    }
    xSemaphoreGive(s_lock);
    return top.finish();                         // strongest first
}

const char* name(Kind k)
{
    switch (k) {
        case Kind::IBeacon:    return "iBeacon";
        case Kind::Registered: return "by MAC";
        case Kind::Other:      return "-";
    }
    return "?";
}

} // namespace ble_scan

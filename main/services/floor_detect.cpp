/* =========================================================
 * Module  : floor_detect (service)
 * Purpose : See floor_detect.h.
 * ========================================================= */
#include "services/floor_detect.h"
#include "services/ble_scan.h"
#include "services/floor_history.h"
#include "core/clock.h"

#include <atomic>
#include <cstdio>
#include "nvs.h"
#include "esp_log.h"

static const char* TAG = "floor";

namespace {

using floor_history::Type;

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t EVAL_MS      = 250;      // decide 4x per second
constexpr uint32_t STALE_MS     = 8000;     // beacon not heard this long: ignored
constexpr int      MARGIN_DB    = 6;        // new floor must beat the current one by this
constexpr uint32_t MOVE_HOLD_MS = 120000;   // "moved recently" lasts 2 min
constexpr uint32_t BLOCK_LOG_MS = 30000;    // same blocked reason logged at most every 30 s
constexpr int      MAX_SEEN     = 24;

constexpr const char* NVS_NS = "floor";

std::atomic<int>  s_floor{-1};
std::atomic<int>  s_threshold{floor_detect::DEFAULT_THRESHOLD};
uint32_t s_last_eval = 0;
uint32_t s_last_move = 0;
bool     s_ever_moved = false;
bool     s_was_moving = false;
bool     s_scan_on = true;                  // as last decided (for history)

// Last blocked event logged (to avoid one per 250 ms)
Type     s_block_type = Type::Boot;
int      s_block_floor = -1;
uint32_t s_block_at = 0;

void save_int(const char* key, int v)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i32(h, key, v);
    nvs_commit(h);
    nvs_close(h);
}

// Best (strongest) beacon per floor among our beacons
int collect(floor_detect::FloorView* out, int max)
{
    ble_scan::Seen seen[MAX_SEEN];             // ~1 KB stack; called from 2 tasks
    int n = ble_scan::snapshot(seen, MAX_SEEN, STALE_MS, floor_detect::WINDOW_MS, true);
    int m = 0;
    for (int i = 0; i < n; i++) {               // seen[] is strongest first
        int f = seen[i].floor;
        bool have = false;
        for (int k = 0; k < m; k++) if (out[k].floor == f) { have = true; break; }
        if (have || m >= max) continue;
        out[m++] = { f, seen[i].rssi, seen[i].hits };
    }
    return m;
}

void set_floor(int f, const char* why, int rssi, int hits)
{
    int old = s_floor.exchange(f);
    if (old == f) return;
    if (old < 0) {
        ESP_LOGI(TAG, ">>> FLOOR %d (%s)", f, why);
        floor_history::add(Type::First, -1, f, rssi, hits);
    } else {
        ESP_LOGI(TAG, ">>> FLOOR %d -> %d (%s)", old, f, why);
        floor_history::add(Type::Switch, old, f, rssi, hits);
    }
    save_int("last", f);
}

void log_block(Type t, int cur, const floor_detect::FloorView& best, int extra)
{
    uint32_t now = clock_ms::now();
    if (t == s_block_type && best.floor == s_block_floor && now - s_block_at < BLOCK_LOG_MS) return;
    s_block_type = t;
    s_block_floor = best.floor;
    s_block_at = now;
    floor_history::add(t, cur, best.floor, best.rssi, best.hits, extra);
}

} // namespace

namespace floor_detect {

void init()
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        int32_t v;
        if (nvs_get_i32(h, "thr", &v) == ESP_OK) s_threshold = v;
        if (nvs_get_i32(h, "last", &v) == ESP_OK) s_floor = v;
        nvs_close(h);
    }
    floor_history::add(Type::Boot, -1, s_floor);
    if (s_floor >= 0) ESP_LOGI(TAG, "Last floor %d restored (threshold %d dBm)", (int)s_floor, (int)s_threshold);
    else              ESP_LOGI(TAG, "Floor unknown until a beacon is close (threshold %d dBm)", (int)s_threshold);
}

void update(bool moving)
{
    uint32_t now = clock_ms::now();
    if (moving) { s_last_move = now; s_ever_moved = true; }
    if (moving != s_was_moving) {
        s_was_moving = moving;
        floor_history::add(moving ? Type::Moving : Type::Stopped, s_floor, s_floor);
    }
    if (!clock_ms::elapsed(s_last_eval, EVAL_MS)) return;
    s_last_eval = now;

    // Listen only while the floor can change. Unknown floor: also for the
    // first 2 min after power-on (a parked cart's floor cannot change, so
    // scanning forever would only drain the battery; it is found on the
    // next move).
    bool scan = moved_recently() || (s_floor < 0 && now < MOVE_HOLD_MS);
    if (scan != s_scan_on) {
        s_scan_on = scan;
        floor_history::add(scan ? Type::ScanOn : Type::ScanOff, s_floor, s_floor);
        ESP_LOGI(TAG, "BLE scan %s", scan ? "ON (cart moving)" : "OFF (parked 2 min: floor cannot change)");
    }
    ble_scan::set_wanted(scan);

    FloorView f[MAX_SEEN];
    int n = collect(f, MAX_SEEN);
    int cur = s_floor;
    int thr = s_threshold;

    // Strongest CLOSE floor (rules 1 and 2)
    const FloorView* best = nullptr;
    const FloorView* mine = nullptr;
    for (int i = 0; i < n; i++) {
        if (f[i].floor == cur) mine = &f[i];
        if (f[i].rssi >= thr && f[i].hits >= MIN_HITS && (!best || f[i].rssi > best->rssi)) best = &f[i];
    }
    if (!best || best->floor == cur) return;

    char why[48];
    snprintf(why, sizeof why, "beacon %d dBm, %d packets in 6 s", best->rssi, best->hits);
    if (cur < 0) {                                        // first fix: no motion needed
        set_floor(best->floor, why, best->rssi, best->hits);
        return;
    }
    if (mine && best->rssi < mine->rssi + MARGIN_DB) {    // rule 3
        log_block(Type::BlockMargin, cur, *best, mine->rssi);
        return;
    }
    if (!moved_recently()) {                              // rule 4
        log_block(Type::BlockParked, cur, *best, 0);
        return;
    }
    set_floor(best->floor, why, best->rssi, best->hits);
}

int current()   { return s_floor; }
int threshold() { return s_threshold; }

bool set_threshold(int dbm)
{
    if (dbm < -100 || dbm > -30) return false;
    s_threshold = dbm;
    save_int("thr", dbm);
    ESP_LOGI(TAG, "Threshold set to %d dBm", dbm);
    return true;
}

int view(FloorView* out, int max) { return collect(out, max); }

bool moved_recently()
{
    return s_ever_moved && !clock_ms::elapsed(s_last_move, MOVE_HOLD_MS);
}

} // namespace floor_detect

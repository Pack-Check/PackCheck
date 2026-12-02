/* =========================================================
 * Module  : floor_rule (logic)
 * Purpose : The floor rules, without BLE, NVS or clocks:
 *             - which floor numbers are valid
 *             - strongest beacon per floor
 *             - the sticky floor decision (rules 1-4, floor_detect.h)
 * Floors  : 0..MAX_FLOOR. MAX_FLOOR is 127 because floors are stored
 *           as int8_t (beacon list in NVS, floor diary). The limit
 *           used to be 199, so floors 128-199 wrapped to negative
 *           values and looked "unknown" (PR #39 review). 127 keeps
 *           the stored layouts unchanged; no hotel has more floors.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace logic {

constexpr int MAX_FLOOR = 127;
static_assert(MAX_FLOOR <= INT8_MAX, "floors are stored as int8_t");

inline bool floor_valid(int f) { return f >= 0 && f <= MAX_FLOOR; }

// One floor as heard by the cart (its strongest beacon).
struct FloorSignal { int floor; int rssi; int hits; };

// in[] must be strongest first (ble_scan::snapshot order).
// out[] gets the first = strongest entry of each floor.
template <typename Seen>
int best_per_floor(const Seen* in, int n, FloorSignal* out, int max)
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        int f = in[i].floor;
        bool have = false;
        for (int k = 0; k < m; k++) if (out[k].floor == f) { have = true; break; }
        if (have || m >= max) continue;
        out[m++] = { f, in[i].rssi, in[i].hits };
    }
    return m;
}

// ---------------------------------------------------------
// Sticky floor decision
// ---------------------------------------------------------
enum class FloorAction {
    Keep,          // nothing close, or the close one is the current floor
    First,         // floor was unknown: take it (no motion needed)
    Switch,        // change to 'best'
    BlockMargin,   // rule 3: not MARGIN_DB stronger than the current floor's beacon
    BlockParked,   // rule 4: cart has not moved recently
};

struct FloorParams {
    int  threshold_dbm;   // rule 1: "close"
    int  min_hits;        // rule 2: packets in the window
    int  margin_db;       // rule 3
};

struct FloorDecision {
    FloorAction action;
    FloorSignal best;      // valid unless action == Keep
    int         mine_rssi; // current floor's beacon dBm, or 0 if not heard
};

inline FloorDecision decide_floor(const FloorSignal* f, int n, int current,
                                  bool moved_recently, const FloorParams& p)
{
    const FloorSignal* best = nullptr;
    const FloorSignal* mine = nullptr;
    for (int i = 0; i < n; i++) {
        if (f[i].floor == current) mine = &f[i];
        if (f[i].rssi >= p.threshold_dbm && f[i].hits >= p.min_hits &&
            (!best || f[i].rssi > best->rssi))
            best = &f[i];
    }
    FloorDecision d{ FloorAction::Keep, { -1, 0, 0 }, mine ? mine->rssi : 0 };
    if (!best || best->floor == current) return d;
    d.best = *best;
    if (current < 0)                                       d.action = FloorAction::First;
    else if (mine && best->rssi < mine->rssi + p.margin_db) d.action = FloorAction::BlockMargin;
    else if (!moved_recently)                              d.action = FloorAction::BlockParked;
    else                                                   d.action = FloorAction::Switch;
    return d;
}

} // namespace logic

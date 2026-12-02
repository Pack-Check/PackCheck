/* =========================================================
 * Module  : floor_detect (service)
 * Purpose : Decides which floor the cart is on, from the BLE
 *           table (ble_scan) and motion.
 * Rule    : A cart only changes floor by leaving a lift, and
 *           then it passes right by that floor's lobby beacon.
 *           So the floor changes ONLY when:
 *             1. a beacon of another floor is CLOSE: smoothed
 *                signal >= threshold (default -65 dBm), and
 *             2. it was heard at least MIN_HITS times in the
 *                last 6 s (not a single lucky packet; a 500 ms
 *                beacon of which Wi-Fi lets ~50% through gives ~6), and
 *             3. if the current floor's beacon is also heard,
 *                the new one is stronger by MARGIN_DB, and
 *             4. the cart moved in the last 2 minutes
 *                (a parked cart never changes floor).
 *           Otherwise the floor STAYS, however weak its own
 *           beacon gets (v1 problem: in far corners the beacon
 *           through the slab was "strongest" and the floor
 *           jumped). Signals through a slab are usually -80 to
 *           -95 dBm, so they never pass rule 1.
 *           At boot the last floor is restored from NVS; with
 *           none saved, the first close beacon sets it (no
 *           motion needed).
 * Scanning: BLE listens only while the floor can change: cart
 *           moved in the last 2 min, or floor unknown. Parked:
 *           radio off (saves power). Every decision, blocked
 *           switch and motion change goes to floor_history.
 * Threads : update() from the app task; the rest from anywhere.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "logic/floor_rule.h"

namespace floor_detect {

constexpr int      DEFAULT_THRESHOLD = -65;     // dBm
constexpr uint32_t WINDOW_MS = 6000;           // packets counted over this
constexpr int      MIN_HITS  = 3;              // packets needed in WINDOW_MS

void init();                       // after NVS
void update(bool moving);          // app task, every tick (runs 4x per second)
int  current();                    // -1 = unknown

int  threshold();
bool set_threshold(int dbm);       // -100..-30, saved in NVS

// For 'floor watch': best beacon per floor right now
using FloorView = logic::FloorSignal;   // { floor, rssi, hits }
int  view(FloorView* out, int max);
bool moved_recently();

} // namespace floor_detect

/* =========================================================
 * Module  : tof (service)
 * Purpose : Brings up both VL53L0X sensors and provides filtered
 *           distances in mm.
 * Setup   : Same as v1:
 *             TOF1 woken first and moved to 0x30, TOF2 stays 0x29
 *             signal limit 0.1 MCPS, VCSEL 18/14 (long range),
 *             66 ms timing budget, continuous ranging
 *           Filter (v1): reject <=0 or >= 2000 mm, median of last
 *           5, then EMA 0.3. Short dropouts hold the last good value.
 *           NEW vs v1: no valid reading for > 1 s = no_target, so a
 *           removed bag can't leave a stale "near" value behind.
 * Notes   : update() never waits: it only collects readings that
 *           are ready (~every 70 ms per sensor).
 * ========================================================= */
#pragma once

#include <cstdint>

namespace tof {

enum class Id : uint8_t { Tof1 = 0, Tof2 = 1, Count = 2 };

struct Reading {
    int      mm;          // filtered distance, -1 if none yet
    int      raw_mm;      // last raw value (for diagnostics)
    bool     ok;          // sensor initialised and responding
    bool     no_target;   // nothing in range for > NO_TARGET_MS:
                          //   treat as "far / empty", ignore mm
    uint32_t age_ms;      // time since last valid reading
};

bool init();              // both sensors; true if at least one works
void update();            // call every ~10 ms
Reading get(Id id);

bool sleep();             // stop ranging + XSHUT low (power saving)
bool wake();              // full re-init (addresses are lost in shutdown), ~250 ms
bool asleep();            // true between sleep() and wake()

void set_verbose(bool on);
bool verbose();

} // namespace tof

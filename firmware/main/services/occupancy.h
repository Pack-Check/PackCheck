/* =========================================================
 * Module  : occupancy (service)
 * Purpose : Decides EMPTY / OCCUPIED (bags on the cart).
 * Origin  : v1 Occupancy.cpp, same rule and thresholds:
 *             TOF1 = far sensor, TOF2 = near sensor
 *             OCCUPIED if far  is >= 100 mm closer than calibrated
 *                      or near is >=  70 mm closer than calibrated
 *             a change must hold for 1.5 s before it counts
 * Changes : - NOT_CALIBRATED / UNKNOWN states instead of silently
 *             reporting EMPTY (v1).
 *           - "No target" counts as empty for that sensor (a bag in
 *             front of a sensor always gives a reading).
 *           - A sensor calibrated as NO_TARGET (sees nothing when
 *             empty) reports occupied when anything appears.
 *           - Reports Loaded / Unloaded events for the task logic.
 * ========================================================= */
#pragma once

namespace occupancy {

enum class State  { NotCalibrated, Unknown, Empty, Occupied };
enum class Change { None, Loaded, Unloaded };

struct Debug {
    int  far_mm, near_mm;        // current filtered (-1 = none)
    int  far_diff, near_diff;    // calibrated - current (+ = closer)
    bool far_no_target, near_no_target;
    bool raw_occupied;           // decision before the 1.5 s filter
};

void   init();
Change update();       // call every ~10 ms; evaluates every 100 ms
State  state();
Debug  debug();
void   reset();        // e.g. after recalibration

const char* name(State s);

} // namespace occupancy

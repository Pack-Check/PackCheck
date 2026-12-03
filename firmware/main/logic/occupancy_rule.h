/* =========================================================
 * Module  : occupancy_rule (logic)
 * Purpose : Does ONE distance sensor see a load? (v1 rule)
 *             baseline = distance  -> occupied if the reading is at
 *                                     least 'threshold_mm' closer
 *             baseline = NO_TARGET -> anything in range = occupied
 *           The 1.5 s stability filter stays in services/occupancy.
 * ========================================================= */
#pragma once

namespace logic {

constexpr int BASELINE_NO_TARGET = -1;   // = calibration::NO_TARGET
constexpr int DIFF_NO_BASELINE   = 9999; // diff reported when baseline is NO_TARGET

struct SensorView {
    bool usable;      // sensor working and giving something meaningful
    bool no_target;   // nothing in range for a while
    int  mm;          // filtered distance
};

// diff = baseline - reading (for the debug screen), 0 if not judged.
inline bool sensor_sees_load(const SensorView& r, int baseline_mm, int threshold_mm, int& diff)
{
    diff = 0;
    if (!r.usable || r.no_target || r.mm <= 0) return false;
    if (baseline_mm == BASELINE_NO_TARGET) { diff = DIFF_NO_BASELINE; return true; }
    diff = baseline_mm - r.mm;
    return diff >= threshold_mm;
}

} // namespace logic

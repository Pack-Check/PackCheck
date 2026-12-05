/* =========================================================
 * Module  : calibration_rule (logic)
 * Purpose : Decide one sensor's empty-cart baseline from the
 *           samples collected during calibration.
 * Rule    : 1. enough valid samples (>= min_valid_pct)  -> median
 *           2. sensor stopped responding at any point     -> SensorDown
 *              (calibration fails for that sensor)
 *           3. almost no valid samples (<= max_notarget)  -> NoTarget
 *              (sensor works but sees nothing when empty)
 *           4. anything in between                        -> Unstable
 * Why     : Before PR #39 review, a sensor that failed near the end
 *           was judged by its LAST reading only, so it was stored as
 *           NO_TARGET even with enough good samples; once it recovered,
 *           the empty cart could look occupied. Rule 1 now comes first,
 *           and a sensor that went down is never taken as "no target".
 * ========================================================= */
#pragma once

#include <algorithm>

namespace logic {

enum class Baseline { Value, NoTarget, SensorDown, Unstable };

struct BaselineParams {
    int slots;              // sample slots taken (denominator)
    int min_valid_pct;      // >= this: real baseline
    int max_notarget_pct;   // <= this: "no target"
};

// buf[0..n) = valid samples (mm); sorted in place when a median is taken.
inline Baseline decide_baseline(int* buf, int n, bool sensor_went_down,
                                const BaselineParams& p, int& out_mm)
{
    out_mm = -1;
    int pct = p.slots > 0 ? (n * 100) / p.slots : 0;
    if (n > 0 && pct >= p.min_valid_pct) {
        std::sort(buf, buf + n);
        out_mm = buf[n / 2];
        return Baseline::Value;
    }
    if (sensor_went_down)          return Baseline::SensorDown;
    if (pct <= p.max_notarget_pct) return Baseline::NoTarget;
    return Baseline::Unstable;
}

} // namespace logic

/* =========================================================
 * Module  : occupancy (service)
 * Purpose : See occupancy.h.
 * ========================================================= */
#include "services/occupancy.h"
#include "services/calibration.h"
#include "services/tof.h"
#include "core/clock.h"
#include "logic/occupancy_rule.h"

#include "esp_log.h"

static const char* TAG = "occupancy";

namespace {

// ---------------------------------------------------------
// SECTION: Thresholds (same as v1)
// ---------------------------------------------------------
constexpr int      FAR_THRESHOLD_MM  = 100;
constexpr int      NEAR_THRESHOLD_MM = 70;
constexpr uint32_t STABLE_MS         = 1500;
constexpr uint32_t EVAL_EVERY_MS     = 100;

occupancy::State s_state = occupancy::State::NotCalibrated;
occupancy::Debug s_dbg = {};
bool     s_candidate = false;
uint32_t s_candidate_since = 0;
uint32_t s_last_eval = 0;

} // namespace

namespace occupancy {

void init()  { reset(); }

void reset()
{
    s_state = calibration::is_valid() ? State::Unknown : State::NotCalibrated;
    s_candidate = false;
    s_candidate_since = clock_ms::now();
}

// ---------------------------------------------------------
// SECTION: Evaluation
// ---------------------------------------------------------
Change update()
{
    uint32_t now = clock_ms::now();
    if ((now - s_last_eval) < EVAL_EVERY_MS) return Change::None;
    s_last_eval = now;

    if (!calibration::is_valid()) {
        s_state = State::NotCalibrated;
        return Change::None;
    }

    calibration::Data cal = calibration::get();
    tof::Reading f = tof::get(tof::Id::Tof1);
    tof::Reading n = tof::get(tof::Id::Tof2);

    // A sensor contributes if it is working. "No target" = clearly empty.
    bool f_usable = f.ok && (f.no_target || f.mm > 0);
    bool n_usable = n.ok && (n.no_target || n.mm > 0);
    if (!f_usable && !n_usable) {
        s_state = State::Unknown;
        return Change::None;
    }

    s_dbg.far_mm  = f.mm;   s_dbg.far_no_target  = f.no_target;
    s_dbg.near_mm = n.mm;   s_dbg.near_no_target = n.no_target;
    // Per sensor: baseline distance -> v1 rule; baseline NO_TARGET ->
    // anything appearing in range means occupied.
    // Rule: logic/occupancy_rule.h
    static_assert(logic::BASELINE_NO_TARGET == calibration::NO_TARGET, "same marker");
    bool f_occ = logic::sensor_sees_load({ f_usable, f.no_target, f.mm }, cal.tof1_mm,
                                         FAR_THRESHOLD_MM, s_dbg.far_diff);
    bool n_occ = logic::sensor_sees_load({ n_usable, n.no_target, n.mm }, cal.tof2_mm,
                                         NEAR_THRESHOLD_MM, s_dbg.near_diff);
    bool occupied = f_occ || n_occ;
    s_dbg.raw_occupied = occupied;

    // 1.5 s stability filter
    if (occupied != s_candidate) {
        s_candidate = occupied;
        s_candidate_since = now;
        return Change::None;
    }
    if ((now - s_candidate_since) < STABLE_MS) return Change::None;

    State next = s_candidate ? State::Occupied : State::Empty;
    if (next == s_state) return Change::None;

    State prev = s_state;
    s_state = next;
    ESP_LOGI(TAG, "%s -> %s (far diff %d, near diff %d)",
             name(prev), name(next), s_dbg.far_diff, s_dbg.near_diff);

    if (prev == State::Empty && next == State::Occupied) return Change::Loaded;
    if (prev == State::Occupied && next == State::Empty) return Change::Unloaded;
    return Change::None;    // first decision after boot: no event
}

State state() { return s_state; }
Debug debug() { return s_dbg; }

const char* name(State s)
{
    switch (s) {
        case State::NotCalibrated: return "NOT_CALIBRATED";
        case State::Empty:         return "EMPTY";
        case State::Occupied:      return "OCCUPIED";
        default:                   return "UNKNOWN";
    }
}

} // namespace occupancy

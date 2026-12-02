/* =========================================================
 * Module  : calibration (service)
 * Purpose : Records the EMPTY-cart distances of both TOF sensors
 *           (plus board tilt) and keeps them in flash (NVS).
 * Origin  : v1 Calibration.cpp, same idea and stored values.
 * Changes : - Non-blocking: start() begins, update() collects
 *             samples, done/failed reported by Result.
 *           - Uses the MEDIAN of raw samples (ignores spikes);
 *             v1 used the mean of filtered values.
 *           - 75 sample slots (~5 s); v1 asked for 200 (~13 s).
 *           - A WORKING sensor that sees NOTHING when empty is
 *             recorded as NO_TARGET instead of failing (v1 required
 *             both to see a surface). A sensor that stops responding
 *             during calibration fails it (never NO_TARGET), unless it
 *             already gave enough valid samples (then: their median).
 *             A flickering sensor fails with its name.
 *             Rule: logic/calibration_rule.h.
 *           - Done is reported only after the result is in flash; a
 *             failed save reports Failed and keeps the old calibration.
 *           - Tilt check at boot AND while running (app decides when:
 *             cart still, no task): board tilted more than
 *             TILT_TOLERANCE vs. calibration time = sensor mounting
 *             has probably moved -> recalibration needed.
 *             (v1 used 100 deg, which could never trigger.)
 * ========================================================= */
#pragma once

#include <cstdint>

namespace calibration {

// Baseline value meaning "this sensor sees nothing when the cart is empty".
constexpr int NO_TARGET = -1;

struct Data {
    int   tof1_mm;     // empty-cart distance, far sensor  (or NO_TARGET)
    int   tof2_mm;     // empty-cart distance, near sensor (or NO_TARGET)
    float pitch_deg;
    float roll_deg;
    bool  valid;
};

enum class Result { None, Running, Done, Failed };

bool init();                 // load from NVS
Data get();
bool is_valid();

bool start();                // begin a new calibration (cart empty + still)
Result update();             // call every ~10 ms; Done/Failed reported once
bool running();
const char* last_error();    // reason of the last failure (short, for the screen)
int  progress_percent();

// Tilt vs. calibration time.
//   tilt_ok()            : true if within TILT_TOLERANCE (no side effects);
//                          optional outputs = current differences (deg)
//   invalidate_for_tilt(): mark calibration invalid (saved), logs why
//   check_tilt()         : boot check = tilt_ok() + invalidate if not
// Only meaningful while the cart is still (gravity must be clean).
bool tilt_ok(float* pitch_diff = nullptr, float* roll_diff = nullptr);
void invalidate_for_tilt();
bool check_tilt();

} // namespace calibration

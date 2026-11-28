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
 *           - A sensor that sees NOTHING when empty is recorded as
 *             NO_TARGET instead of failing (v1 required both to see
 *             a surface). A flickering sensor fails with its name.
 *           - Tilt check at boot: if the board is now tilted more
 *             than TILT_TOLERANCE vs. calibration time, the sensor
 *             mounting has probably moved -> recalibration needed.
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
int  progress_percent();

// Check saved tilt vs. now; invalidates if moved. Call once the
// motion service has settled (a few seconds after boot).
bool check_tilt();

} // namespace calibration

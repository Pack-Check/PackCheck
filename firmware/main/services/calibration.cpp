/* =========================================================
 * Module  : calibration (service)
 * Purpose : See calibration.h.
 * ========================================================= */
#include "services/calibration.h"
#include "services/tof.h"
#include "services/motion.h"
#include "core/clock.h"
#include "logic/calibration_rule.h"

#include <algorithm>
#include <cmath>
#include "nvs.h"
#include "esp_log.h"

static const char* TAG = "calib";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr int      SAMPLES          = 75;      // sample slots (~5 s)
constexpr int      MIN_VALID_PCT    = 60;      // >= this: real baseline
constexpr int      MAX_NOTARGET_PCT = 10;      // <= this: "no target"
constexpr uint32_t SAMPLE_EVERY_MS  = 70;      // one TOF measurement period
constexpr uint32_t MAX_DURATION_MS  = 15000;
constexpr int      MAX_VALID_MM     = 2000;
constexpr float    TILT_TOLERANCE   = 20.0f;   // degrees

constexpr const char* NVS_NS  = "calib";
constexpr const char* NVS_KEY = "data_v1";

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
calibration::Data s_data = { 0, 0, 0, 0, false };

bool     s_running = false;
int      s_slots = 0;            // sample slots taken
int      s_n1 = 0, s_n2 = 0;     // valid samples per sensor
bool     s_down1 = false, s_down2 = false;   // sensor stopped responding at some point
int      s_buf1[SAMPLES];
int      s_buf2[SAMPLES];
uint32_t s_started = 0;
uint32_t s_last_sample = 0;

bool save(const calibration::Data& d)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGE(TAG, "Save failed: NVS not available");
        return false;
    }
    esp_err_t e = nvs_set_blob(h, NVS_KEY, &d, sizeof(d));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) ESP_LOGE(TAG, "Save failed: %s", esp_err_to_name(e));
    return e == ESP_OK;
}

bool load()
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    calibration::Data d{};
    size_t len = sizeof(d);
    esp_err_t e = nvs_get_blob(h, NVS_KEY, &d, &len);
    nvs_close(h);
    if (e != ESP_OK || len != sizeof(d)) return false;
    s_data = d;
    return true;
}

const char* s_last_error = "";

// why = short sentence for the screen, hint = extra detail for the log
calibration::Result fail(const char* why, const char* hint = "")
{
    s_running = false;
    s_last_error = why;
    ESP_LOGE(TAG, "CALIBRATION FAILED: %s%s (TOF1 %d, TOF2 %d valid of %d)",
             why, hint, s_n1, s_n2, s_slots);
    return calibration::Result::Failed;
}

} // namespace

namespace calibration {

bool init()
{
    if (load() && s_data.valid) {
        ESP_LOGI(TAG, "Loaded: TOF1 %d mm, TOF2 %d mm, pitch %.1f, roll %.1f",
                 s_data.tof1_mm, s_data.tof2_mm, s_data.pitch_deg, s_data.roll_deg);
        return true;
    }
    ESP_LOGW(TAG, "No calibration saved: cart needs calibrating");
    s_data.valid = false;
    return false;
}

Data get()      { return s_data; }
bool is_valid() { return s_data.valid; }
bool running()  { return s_running; }
const char* last_error() { return s_last_error; }
int  progress_percent() { return s_running ? (s_slots * 100) / SAMPLES : 0; }

bool start()
{
    if (s_running) return false;
    s_running = true;
    s_slots = s_n1 = s_n2 = 0;
    s_down1 = s_down2 = false;
    s_started = s_last_sample = clock_ms::now();
    s_last_error = "";
    ESP_LOGI(TAG, "CALIBRATION STARTED: keep the cart EMPTY and STILL (~5 s)");
    return true;
}

// ---------------------------------------------------------
// SECTION: Sample collection (non-blocking)
// ---------------------------------------------------------
Result update()
{
    if (!s_running) return Result::None;
    uint32_t now = clock_ms::now();

    if ((now - s_started) > MAX_DURATION_MS) return fail("Sensors give no readings", " (timeout)");
    if (motion::state() == motion::State::Moving) return fail("Cart moved, keep it still");
    if ((now - s_last_sample) < SAMPLE_EVERY_MS) return Result::Running;
    s_last_sample = now;

    tof::Reading a = tof::get(tof::Id::Tof1);
    tof::Reading b = tof::get(tof::Id::Tof2);
    if (!a.ok && !b.ok) return fail("Both sensors not working");
    if (!a.ok) s_down1 = true;
    if (!b.ok) s_down2 = true;

    if (a.ok && a.raw_mm > 0 && a.raw_mm < MAX_VALID_MM) s_buf1[s_n1++] = a.raw_mm;
    if (b.ok && b.raw_mm > 0 && b.raw_mm < MAX_VALID_MM) s_buf2[s_n2++] = b.raw_mm;
    if (++s_slots % 25 == 0) ESP_LOGI(TAG, "  %d%%", progress_percent());
    if (s_slots < SAMPLES) return Result::Running;

    // Decide each sensor's empty-cart baseline (rule: logic/calibration_rule.h)
    const logic::BaselineParams p{ SAMPLES, MIN_VALID_PCT, MAX_NOTARGET_PCT };
    int t1 = 0, t2 = 0;
    logic::Baseline r1 = logic::decide_baseline(s_buf1, s_n1, s_down1, p, t1);
    logic::Baseline r2 = logic::decide_baseline(s_buf2, s_n2, s_down2, p, t2);
    if (r1 == logic::Baseline::SensorDown) return fail("TOF1 not working, check its cable");
    if (r2 == logic::Baseline::SensorDown) return fail("TOF2 not working, check its cable");
    if (r1 == logic::Baseline::Unstable || r2 == logic::Baseline::Unstable) {
        ESP_LOGE(TAG, "Unstable: TOF1 %d, TOF2 %d valid of %d", s_n1, s_n2, SAMPLES);
        return fail("Unstable readings, check sensors");
    }
    if (r1 == logic::Baseline::NoTarget) t1 = calibration::NO_TARGET;
    if (r2 == logic::Baseline::NoTarget) t2 = calibration::NO_TARGET;
    if (t1 == calibration::NO_TARGET)
        ESP_LOGW(TAG, "TOF1 sees nothing when empty: any object in range = occupied");
    if (t2 == calibration::NO_TARGET)
        ESP_LOGW(TAG, "TOF2 sees nothing when empty: any object in range = occupied");
    if (t1 == calibration::NO_TARGET && t2 == calibration::NO_TARGET) {
        return fail("Neither sensor sees the cart", ": check sensor direction");
    }

    s_running = false;
    float pitch = 0, roll = 0;
    motion::tilt(pitch, roll);

    // Only a result that is in flash counts: otherwise the screen would
    // say Done and the cart would be uncalibrated after the next reboot.
    // On failure the previous calibration stays in use.
    Data d = { t1, t2, pitch, roll, true };
    if (!save(d)) return fail("Could not save, try again");
    s_data = d;

    ESP_LOGI(TAG, "CALIBRATION COMPLETE: TOF1 %d mm, TOF2 %d mm (-1 = no target), "
                  "pitch %.1f, roll %.1f", t1, t2, pitch, roll);
    return Result::Done;
}

// ---------------------------------------------------------
// SECTION: Mounting check (tilt vs. calibration time)
// ---------------------------------------------------------
bool tilt_ok(float* pitch_diff, float* roll_diff)
{
    if (!s_data.valid) return true;
    float pitch, roll;
    if (!motion::tilt(pitch, roll)) return true;   // no data: don't judge

    float dp = fabsf(pitch - s_data.pitch_deg);
    float dr = fabsf(roll - s_data.roll_deg);
    if (pitch_diff) *pitch_diff = dp;
    if (roll_diff)  *roll_diff  = dr;
    return dp <= TILT_TOLERANCE && dr <= TILT_TOLERANCE;
}

void invalidate_for_tilt()
{
    if (!s_data.valid) return;
    float pitch = 0, roll = 0;
    motion::tilt(pitch, roll);
    ESP_LOGW(TAG, "Board tilt changed (pitch %.1f->%.1f, roll %.1f->%.1f): "
                  "recalibration required", s_data.pitch_deg, pitch, s_data.roll_deg, roll);
    s_data.valid = false;
    if (!save(s_data)) ESP_LOGW(TAG, "Invalid flag not saved: tilt check runs again at boot");
}

bool check_tilt()
{
    if (!s_data.valid) return false;
    float dp = 0, dr = 0;
    if (!tilt_ok(&dp, &dr)) {
        invalidate_for_tilt();
        return false;
    }
    ESP_LOGI(TAG, "Tilt check OK (pitch diff %.1f, roll diff %.1f)", dp, dr);
    return true;
}

} // namespace calibration

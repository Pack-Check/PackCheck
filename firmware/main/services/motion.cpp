/* =========================================================
 * Module  : motion (service)
 * Purpose : Motion detection. See motion.h.
 * ========================================================= */
#include "services/motion.h"
#include "drivers/mpu6050.h"
#include "core/clock.h"

#include <cmath>
#include "esp_log.h"

static const char* TAG = "motion";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning (STARTING VALUES - tune on the real cart)
// ---------------------------------------------------------
constexpr uint32_t SAMPLE_MS        = 20;     // 50 Hz
constexpr uint32_t RESET_GAP_MS     = 500;    // longer gap = restart filters
constexpr uint32_t RETRY_INIT_MS    = 5000;   // retry a missing MPU
constexpr uint32_t VERBOSE_EVERY_MS = 200;

constexpr float GRAVITY_ALPHA   = 0.02f;   // ~1 s gravity tracking
constexpr float ENERGY_ALPHA    = 0.15f;   // ~130 ms smoothing
constexpr float GYRO_AVG_ALPHA  = 0.05f;   // ~0.4 s average of raw gyro
constexpr float GYRO_BIAS_ALPHA = 0.01f;   // slow offset tracking while stationary

// Gyro offset (bias) handling:
//  - WARMUP: after (re)start, ignore 1 s, then take the averaged gyro as offset.
//  - STEADY RE-LEARN: if the accelerometer says "still" AND the gyro reading is
//    steady (not changing) for 5 s, whatever the gyro shows is offset, not
//    rotation. Snap the offset to it. This also recovers a wrong offset.
constexpr uint32_t WARMUP_MS        = 1000;
constexpr uint32_t RESUME_WARMUP_MS = 250;   // after wake-on-motion: offset already known
constexpr uint32_t STEADY_RELEARN_MS = 5000;
constexpr float    GYRO_STEADY_DPS  = 0.5f;   // max wobble to count as "steady"

constexpr float ACC_ON_MS2   = 0.15f;      // start moving above
constexpr float ACC_OFF_MS2  = 0.08f;      // count as still below
constexpr float GYRO_ON_DPS  = 3.0f;
constexpr float GYRO_OFF_DPS = 1.5f;

constexpr uint32_t ON_HOLD_MS  = 300;      // fast start detection
constexpr uint32_t OFF_HOLD_MS = 3000;     // must be still 3 s

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
motion::State s_state = motion::State::Unknown;
bool     s_sensor_ok = false;
bool     s_filters_ready = false;
bool     s_verbose = false;

float s_grav[3] = {};
float s_bias[3] = {};
float s_gavg[3] = {};          // averaged raw gyro
float s_gyro_wobble = 0;       // how much the gyro is changing
uint32_t s_warmup_start = 0;   bool s_warming = true;
bool     s_have_bias = false;  // gyro offset learned at least once
bool     s_quick_warm = false; // resume: short warm-up, keep the offset
bool     s_suspended = false;
uint32_t s_steady_since = 0;   bool s_steady_timing = false;
float s_acc_energy = 0, s_gyro_energy = 0;

uint32_t s_last_sample = 0;
uint32_t s_last_retry = 0;
uint32_t s_last_verbose = 0;
uint32_t s_above_since = 0;  bool s_above_timing = false;
uint32_t s_below_since = 0;  bool s_below_timing = false;

void reset_filters(const mpu6050::Sample& s)
{
    s_grav[0] = s.ax; s_grav[1] = s.ay; s_grav[2] = s.az;
    s_gavg[0] = s.gx; s_gavg[1] = s.gy; s_gavg[2] = s.gz;
    s_acc_energy = s_gyro_energy = s_gyro_wobble = 0;
    s_above_timing = s_below_timing = s_steady_timing = false;
    s_warming = true;
    s_warmup_start = clock_ms::now();
    s_filters_ready = true;
}

} // namespace

namespace motion {

bool init()
{
    s_sensor_ok = mpu6050::init();
    s_state = s_sensor_ok ? State::Stationary : State::Unknown;
    s_filters_ready = false;
    s_last_retry = clock_ms::now();
    if (!s_sensor_ok) {
        ESP_LOGE(TAG, "MPU6050 unavailable; motion = UNKNOWN, retry every %lu s",
                 (unsigned long)(RETRY_INIT_MS / 1000));
    }
    return s_sensor_ok;
}

// ---------------------------------------------------------
// SECTION: Update (called every 10 ms, works at 50 Hz)
// ---------------------------------------------------------
Change update()
{
    if (s_suspended) return Change::None;     // MPU in wake-on-motion mode
    uint32_t now = clock_ms::now();

    // Sensor missing or failed: retry occasionally, report UNKNOWN.
    if (!s_sensor_ok) {
        if ((now - s_last_retry) >= RETRY_INIT_MS) {
            s_last_retry = now;
            s_sensor_ok = mpu6050::init();
            if (s_sensor_ok) { s_state = State::Stationary; s_filters_ready = false; }
        }
        return Change::None;
    }

    if (s_filters_ready && (now - s_last_sample) < SAMPLE_MS) return Change::None;

    mpu6050::Sample smp;
    if (!mpu6050::read(smp)) {
        ESP_LOGE(TAG, "MPU read failed; motion = UNKNOWN");
        s_sensor_ok = false;
        s_last_retry = now;
        State prev = s_state;
        s_state = State::Unknown;
        return (prev == State::Moving) ? Change::Stopped : Change::None;
    }

    // After a long gap (sleep, blocking code) old filter values are stale.
    if (!s_filters_ready || (now - s_last_sample) > RESET_GAP_MS) {
        reset_filters(smp);
        s_last_sample = now;
        return Change::None;
    }
    s_last_sample = now;

    // 1. Gravity per axis
    s_grav[0] += GRAVITY_ALPHA * (smp.ax - s_grav[0]);
    s_grav[1] += GRAVITY_ALPHA * (smp.ay - s_grav[1]);
    s_grav[2] += GRAVITY_ALPHA * (smp.az - s_grav[2]);

    // 2. Movement = sample minus gravity (direction kept)
    float dx = smp.ax - s_grav[0], dy = smp.ay - s_grav[1], dz = smp.az - s_grav[2];
    float acc = sqrtf(dx * dx + dy * dy + dz * dz);

    // 3a. Averaged raw gyro + how much it is changing ("wobble")
    s_gavg[0] += GYRO_AVG_ALPHA * (smp.gx - s_gavg[0]);
    s_gavg[1] += GYRO_AVG_ALPHA * (smp.gy - s_gavg[1]);
    s_gavg[2] += GYRO_AVG_ALPHA * (smp.gz - s_gavg[2]);
    float wx = smp.gx - s_gavg[0], wy = smp.gy - s_gavg[1], wz = smp.gz - s_gavg[2];
    s_gyro_wobble += ENERGY_ALPHA * (sqrtf(wx * wx + wy * wy + wz * wz) - s_gyro_wobble);

    // 3b. Warm-up: no decisions until the sensor has settled.
    if (s_warming) {
        s_acc_energy += ENERGY_ALPHA * (acc - s_acc_energy);
        // First 200 ms after wake-up are unreliable: restart the average.
        if ((now - s_warmup_start) < 200) {
            s_gavg[0] = smp.gx; s_gavg[1] = smp.gy; s_gavg[2] = smp.gz;
        }
        uint32_t warm = s_quick_warm ? RESUME_WARMUP_MS : WARMUP_MS;
        if ((now - s_warmup_start) >= warm) {
            if (!s_quick_warm) {
                s_bias[0] = s_gavg[0]; s_bias[1] = s_gavg[1]; s_bias[2] = s_gavg[2];
                s_have_bias = true;
                ESP_LOGI(TAG, "Gyro offset learned: %.2f %.2f %.2f dps",
                         s_bias[0], s_bias[1], s_bias[2]);
            }
            s_gyro_energy = 0;
            s_warming = false;
            s_quick_warm = false;
        }
        return Change::None;
    }

    // 3c. Rotation without sensor offset
    float rx = smp.gx - s_bias[0], ry = smp.gy - s_bias[1], rz = smp.gz - s_bias[2];
    float gyro = sqrtf(rx * rx + ry * ry + rz * rz);

    s_acc_energy  += ENERGY_ALPHA * (acc  - s_acc_energy);
    s_gyro_energy += ENERGY_ALPHA * (gyro - s_gyro_energy);

    bool above = (s_acc_energy > ACC_ON_MS2)  || (s_gyro_energy > GYRO_ON_DPS);
    bool below = (s_acc_energy < ACC_OFF_MS2) && (s_gyro_energy < GYRO_OFF_DPS);

    if (s_verbose && (now - s_last_verbose) >= VERBOSE_EVERY_MS) {
        s_last_verbose = now;
        ESP_LOGI(TAG, "acc=%.3f m/s2  gyro=%.2f dps  wobble=%.2f  -> %s",
                 s_acc_energy, s_gyro_energy, s_gyro_wobble, name(s_state));
    }

    // 4. Gyro offset maintenance (works in ANY state, so it can't deadlock)
    bool acc_still   = s_acc_energy < ACC_OFF_MS2;
    bool gyro_steady = s_gyro_wobble < GYRO_STEADY_DPS;
    if (acc_still && gyro_steady) {
        if (!s_steady_timing) { s_steady_timing = true; s_steady_since = now; }
        if ((now - s_steady_since) >= STEADY_RELEARN_MS && s_gyro_energy > GYRO_OFF_DPS) {
            ESP_LOGW(TAG, "Gyro offset corrected (showed %.2f dps while still)", s_gyro_energy);
            s_bias[0] = s_gavg[0]; s_bias[1] = s_gavg[1]; s_bias[2] = s_gavg[2];
            s_gyro_energy = 0;
            s_steady_timing = false;
        }
    } else {
        s_steady_timing = false;
    }
    if (s_state != State::Moving && below) {   // slow drift tracking
        s_bias[0] += GYRO_BIAS_ALPHA * (smp.gx - s_bias[0]);
        s_bias[1] += GYRO_BIAS_ALPHA * (smp.gy - s_bias[1]);
        s_bias[2] += GYRO_BIAS_ALPHA * (smp.gz - s_bias[2]);
    }

    // 5. Hysteresis state machine
    Change change = Change::None;

    if (s_state != State::Moving) {
        if (above) {
            if (!s_above_timing) { s_above_timing = true; s_above_since = now; }
            if ((now - s_above_since) >= ON_HOLD_MS) {
                s_state = State::Moving;
                s_below_timing = false;
                change = Change::StartedMoving;
            }
        } else {
            s_above_timing = false;
        }
    } else {
        if (below) {
            if (!s_below_timing) { s_below_timing = true; s_below_since = now; }
            if ((now - s_below_since) >= OFF_HOLD_MS) {
                s_state = State::Stationary;
                s_above_timing = false;
                change = Change::Stopped;
            }
        } else {
            s_below_timing = false;
        }
    }
    return change;
}

// ---------------------------------------------------------
// SECTION: Power saving hand-over
// ---------------------------------------------------------
bool suspend(int wake_threshold_mg)
{
    if (!s_sensor_ok || s_state == State::Moving) return false;
    if (!mpu6050::motion_wake_enter(wake_threshold_mg)) return false;
    s_suspended = true;
    return true;
}

void resume()
{
    if (!s_suspended) return;
    s_suspended = false;
    if (!mpu6050::motion_wake_exit()) {
        s_sensor_ok = false;               // normal retry path re-initialises it
        s_last_retry = clock_ms::now();
        return;
    }
    s_filters_ready = false;               // fresh gravity, keep the gyro offset
    s_quick_warm = s_have_bias;
}

bool suspended() { return s_suspended; }

bool tilt(float& pitch_deg, float& roll_deg)
{
    if (!s_sensor_ok || !s_filters_ready) return false;
    constexpr float RAD2DEG = 57.29578f;
    float gx = s_grav[0], gy = s_grav[1], gz = s_grav[2];
    roll_deg  = atan2f(gy, gz) * RAD2DEG;
    pitch_deg = atan2f(-gx, sqrtf(gy * gy + gz * gz)) * RAD2DEG;
    return true;
}

State state()        { return s_state; }
Debug debug()        { return { s_acc_energy, s_gyro_energy }; }
void set_verbose(bool on) { s_verbose = on; }
bool verbose()       { return s_verbose; }

const char* name(State s)
{
    switch (s) {
        case State::Moving:     return "MOVING";
        case State::Stationary: return "STATIONARY";
        default:                return "UNKNOWN";
    }
}

} // namespace motion

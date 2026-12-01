/* =========================================================
 * Module  : motion (service)
 * Purpose : Decides MOVING / STATIONARY from MPU6050 data.
 * Inputs  : mpu6050 samples at 50 Hz
 * Outputs : state() and a Change on each transition
 *           (StartedMoving is the future BLE scan trigger).
 * Method  : 1. track gravity per axis (slow filter, ~1 s)
 *           2. subtract it -> real movement, any direction
 *           3. add gyro rotation (turning the cart)
 *           4. smooth, then hysteresis:
 *              MOVING after 300 ms above ON threshold,
 *              STATIONARY after 3 s below OFF threshold.
 * Why     : v1 compared |a| sample-to-sample, which hides gentle
 *           horizontal pushes (4-6 s delay). Field-tune the
 *           thresholds in motion.cpp using debug output.
 * ========================================================= */
#pragma once

namespace motion {

enum class State  { Unknown, Stationary, Moving };
enum class Change { None, StartedMoving, Stopped };

struct Debug {
    float acc_energy;    // m/s^2, smoothed dynamic acceleration
    float gyro_energy;   // deg/s, smoothed rotation rate
};

bool init();           // starts the MPU; false if sensor missing

// Power saving: while parked the MPU sleeps in wake-on-motion mode
// (INT pin wakes the CPU). suspend() hands over, resume() takes back.
// The learned gyro offset is kept, so resume() decides within ~0.25 s
// instead of re-learning for 1 s (the cart is usually moving by then).
bool suspend(int wake_threshold_mg);
void resume();
bool suspended();
Change update();       // call every ~10 ms; samples at 50 Hz internally
State state();
Debug debug();

// Tilt of the board from tracked gravity (degrees), same formula as v1.
// Returns false until the sensor has data.
bool tilt(float& pitch_deg, float& roll_deg);

void set_verbose(bool on);   // log energies 5x per second (tuning)
bool verbose();

const char* name(State s);

} // namespace motion

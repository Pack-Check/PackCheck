/* =========================================================
 * Module  : mpu6050 (driver)
 * Purpose : Reads acceleration + rotation from the MPU6050.
 * Outputs : Sample in m/s^2 (accel) and deg/s (gyro).
 * Config  : Same as v1: +/-2 g, +/-250 deg/s, ~21 Hz low-pass.
 * Power   : motion_wake_enter(): gyros off, accelerometer samples
 *           20x per second in low-power cycle mode (~0.1 mA) and
 *           raises INT (latched HIGH) when the cart is moved.
 *           motion_wake_exit(): back to normal measuring.
 * Notes   : read() fetches all 6 axes in ONE I2C transfer
 *           (v1 read X, Y, Z separately = 3 different moments).
 *           Knows nothing about "moving"; that is services/motion.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace mpu6050 {

struct Sample {
    float ax, ay, az;   // m/s^2
    float gx, gy, gz;   // deg/s
};

bool init();             // probe, wake, configure. false if not found.
bool is_ok();            // last init/read succeeded
bool read(Sample& out);  // false on I2C error
bool sleep();            // lowest power, no readings
bool wake();             // back to measuring (keeps configuration)

// Low-power wake-on-motion. threshold_mg: movement that raises INT.
bool motion_wake_enter(int threshold_mg);
bool motion_wake_exit();         // normal measuring again; clears INT
bool clear_interrupt();          // read INT_STATUS (releases the latched INT)

} // namespace mpu6050

/* =========================================================
 * Module  : power (core)
 * Purpose : Lets the CPU sleep when the cart has nothing to do.
 * How     : ESP-IDF power management with automatic light sleep:
 *           the CPU sleeps whenever no task needs it and wakes
 *           for timers, Wi-Fi beacons (connection stays up), and
 *           the wake sources below.
 *           The app holds a "busy" lock while it is ACTIVE (task,
 *           moving, screen on, calibration, update ...); releasing
 *           it lets the CPU sleep between events.
 * Wake    : - any button (active LOW)
 *           - MPU6050 INT on pins::MPU_INT (wake-on-motion, HIGH)
 *           - console UART (the first characters typed are lost:
 *             press Enter once, then type the command)
 *           - MQTT message (the network task pokes the app task)
 * Notes   : All GPIOs used by the cart keep their level while the
 *           CPU sleeps (no floating XSHUT / display / buzzer pins).
 *           If power management is not enabled in sdkconfig the
 *           module logs a warning and the cart simply never sleeps.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace power {

// What woke the app task out of IDLE (bit mask)
enum Wake : uint32_t {
    WAKE_BUTTON = 1u << 0,
    WAKE_MOTION = 1u << 1,
};

bool init();                         // early in app_main (PM config, pins, ISR service)
void set_app_task(TaskHandle_t t);   // task to notify on button / motion wake

// Allow the CPU to sleep (true) or keep it awake (false).
void allow_sleep(bool allow);
bool sleep_allowed();                // true = CPU may sleep now

// Arm / disarm the button + motion wake interrupts (armed only while IDLE).
void arm_wake(bool on);
uint32_t take_wake_flags();          // returns and clears Wake bits

// Console override for testing: keep the CPU awake.
void set_stay_awake(bool on);
bool stay_awake();

bool supported();                    // power management available in this build

} // namespace power

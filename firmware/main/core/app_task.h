/* =========================================================
 * Module  : app_task
 * Purpose : The cart's main loop. Runs every 10 ms while ACTIVE,
 *           updates all drivers/services and reacts to their events.
 *           IDLE (parked, nothing to do): runs once per second or at
 *           once on a button / motion / MQTT wake-up; the CPU sleeps
 *           in between (see core/power.h).
 * Notes   : Must never block. Anything slow (network, TLS)
 *           belongs in the connectivity task, not here.
 *           Step 2: contains a button/buzzer test mapping that
 *           is replaced by the real TaskManager in Step 4.
 * ========================================================= */
#pragma once

namespace app_task {

bool start();

// For the console: "ACTIVE", "IDLE (CPU sleeping)" or "IDLE (occupancy check)"
const char* power_mode();

} // namespace app_task

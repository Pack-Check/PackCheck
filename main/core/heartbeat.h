/* =========================================================
 * Module  : heartbeat
 * Purpose : Proves the system is alive. Logs uptime and memory
 *           every second and feeds the task watchdog.
 * Notes   : Temporary for Step 1. Later replaced by the app
 *           task's own watchdog feed and periodic diagnostics.
 * ========================================================= */
#pragma once

namespace heartbeat {

// Starts the heartbeat task. Returns false if it could not start.
bool start();

} // namespace heartbeat

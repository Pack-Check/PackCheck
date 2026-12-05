/* =========================================================
 * Module  : heartbeat
 * Purpose : Proves the system is alive. Logs uptime and memory
 *           every 10 s.
 * Notes   : Later replaced by periodic MQTT diagnostics.
 * ========================================================= */
#pragma once

namespace heartbeat {

// Starts the heartbeat task. Returns false if it could not start.
bool start();

} // namespace heartbeat

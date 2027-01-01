/* =========================================================
 * Module  : system_info
 * Purpose : Report what is running and why it last restarted.
 * Outputs : Boot banner on the log; helpers reused later by
 *           the MQTT diagnostics message.
 * ========================================================= */
#pragma once

#include <cstddef>

namespace system_info {

// Prints firmware version, chip, memory and last reset reason.
void log_boot_banner();

// Short text for the last reset reason, e.g. "POWER_ON", "WATCHDOG".
const char* reset_reason_text();

// True if the last reset was caused by a crash or watchdog.
bool last_reset_was_fault();

size_t free_internal_ram();
size_t free_psram();
size_t min_free_internal_ram();   // lowest value since boot
size_t largest_free_internal_ram(); // largest contiguous block (fragmentation check)

} // namespace system_info

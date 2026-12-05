/* =========================================================
 * Module  : battery (service)
 * Purpose : Battery voltage, percentage and protection level.
 * Inputs  : fuel_gauge every 5 s
 * Outputs : percent(), volts(), level()
 * Notes   : Two percentage sources are kept during validation:
 *             - gauge SOC  (chip's own estimate)
 *             - curve      (v1's voltage -> % table)
 *           Diagnostic log compares them. Once validated against a
 *           multimeter and a full charge/discharge, one is chosen.
 *           level() is what protects the battery: the app will
 *           react to Low / Critical (power saving, shutdown).
 * ========================================================= */
#pragma once

#include <cstdint>

namespace battery {

enum class Level { Unknown, Ok, Low, Critical };

bool init();
void update();            // call often; reads every 5 s

float   volts();          // smoothed cell voltage, 0 if unknown
uint8_t percent();        // 0-100 (source: see notes)
float   gauge_soc();      // chip SOC %, -1 if unknown
float   curve_percent();  // v1 curve %, -1 if unknown
Level   level();
const char* name(Level l);

void set_verbose(bool on);
bool verbose();
bool quick_start();       // diagnostic: restart the gauge estimate

} // namespace battery

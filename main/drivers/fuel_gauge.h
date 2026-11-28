/* =========================================================
 * Module  : fuel_gauge (driver)
 * Purpose : Reads the MAX1704x battery gauge at I2C 0x36.
 * Hardware: CELL/VDD wired to the raw LiPo (not the boost
 *           output), so it measures the true cell voltage.
 * Notes   : MAX17043 and MAX17048 share address and registers.
 *           VCELL is the same for both: raw * 78.125 uV
 *           (= (raw >> 4) * 1.25 mV).
 *           v1 used raw * 1.25 mV without the >> 4 (16x too
 *           large) and patched it with a +0.41 V offset.
 *           SOC (%) is the chip's own ModelGauge estimate.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace fuel_gauge {

struct Raw {
    uint16_t vcell;     // register 0x02
    uint16_t soc;       // register 0x04 (high byte = %, low byte = 1/256 %)
    uint16_t version;   // register 0x08 (chip identification)
    uint16_t config;    // register 0x0C
};

bool init();                 // probe + read version; false if not found
bool is_ok();
bool read_raw(Raw& out);     // false on I2C error

// Conversions
float volts(uint16_t vcell);
float soc_percent(uint16_t soc);
const char* chip_name(uint16_t version);

// Restart the gauge's internal estimate (only when the battery is
// at rest; see datasheet "Quick-Start").
bool quick_start();

} // namespace fuel_gauge

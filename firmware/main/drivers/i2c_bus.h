/* =========================================================
 * Module  : i2c_bus (driver)
 * Purpose : Owns both I2C buses:
 *             Sensors: MPU6050 and VL53L0X x2
 *             Gauge  : MAX17048 fuel gauge only
 * Notes   : - ESP-IDF I2C master driver is thread-safe per bus,
 *             so drivers on different tasks may share it.
 *           - Holds both TOF sensors in shutdown (XSHUT LOW) at
 *             init. Both start at address 0x29, so leaving them
 *             awake would put two devices on one address. The TOF
 *             driver (later step) wakes and re-addresses them.
 *           - Speed 300 kHz, same as v1.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "driver/i2c_master.h"

namespace i2c_bus {

enum class Bus { Sensors, Gauge };

// False only if the sensor bus fails. A failed gauge bus is logged and
// the battery level stays unknown.
bool init();

// Add a 7-bit device. Returns nullptr on failure.
i2c_master_dev_handle_t add_device(uint8_t address, Bus bus = Bus::Sensors);

// Remove a device handle (e.g. after a sensor changes address).
void remove_device(i2c_master_dev_handle_t dev);

// True if a device ACKs at this address.
bool probe(uint8_t address, Bus bus = Bus::Sensors);

// Log every address that responds on the sensor bus, and whether the
// fuel gauge responds on its own bus (boot diagnostic).
void scan_and_log();

// Register helpers (timeouts handled inside).
esp_err_t write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value);
esp_err_t write_bytes(i2c_master_dev_handle_t dev, const uint8_t* data, size_t len);
esp_err_t read_regs(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t* out, size_t len);

} // namespace i2c_bus

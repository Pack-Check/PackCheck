/* =========================================================
 * Module  : i2c_bus (driver)
 * Purpose : Owns the single I2C bus shared by MPU6050,
 *           VL53L0X x2 and MAX17043.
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

bool init();

// Add a 7-bit device. Returns nullptr on failure.
i2c_master_dev_handle_t add_device(uint8_t address);

// Remove a device handle (e.g. after a sensor changes address).
void remove_device(i2c_master_dev_handle_t dev);

// True if a device ACKs at this address.
bool probe(uint8_t address);

// Log every address that responds (boot diagnostic).
void scan_and_log();

// Register helpers (timeouts handled inside).
esp_err_t write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value);
esp_err_t write_bytes(i2c_master_dev_handle_t dev, const uint8_t* data, size_t len);
esp_err_t read_regs(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t* out, size_t len);

} // namespace i2c_bus

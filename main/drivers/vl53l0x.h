/* =========================================================
 * Module  : vl53l0x (driver)
 * Purpose : One VL53L0X time-of-flight distance sensor.
 * Origin  : Init/tuning sequence ported from the Pololu VL53L0X
 *           Arduino library (used by v1), adapted to ESP-IDF.
 * Notes   : - init() blocks briefly (boot / re-init only).
 *           - Ranging is NON-BLOCKING: start_continuous(), then
 *             poll try_read(). v1 waited inside the loop.
 *           - Each instance owns one I2C device handle; changing
 *             the address re-creates the handle.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "driver/i2c_master.h"

class Vl53l0x {
public:
    enum class VcselType { PreRange, FinalRange };

    // Start talking to a sensor at 'address' (default 0x29).
    bool init(uint8_t address = 0x29);
    bool set_address(uint8_t new_address);
    uint8_t address() const { return addr_; }

    bool set_signal_rate_limit(float mcps);
    bool set_vcsel_pulse_period(VcselType type, uint8_t period_pclks);
    bool set_timing_budget_us(uint32_t budget_us);
    uint32_t timing_budget_us() const { return budget_us_; }

    bool start_continuous();
    bool stop_continuous();

    // Non-blocking: true + mm if a new measurement was ready.
    // On I2C error returns false and sets error().
    bool try_read(uint16_t& mm);
    bool error() const { return error_; }

private:
    struct Enables  { bool tcc, msrc, dss, pre_range, final_range; };
    struct Timeouts {
        uint16_t pre_range_vcsel_period_pclks, final_range_vcsel_period_pclks;
        uint16_t msrc_dss_tcc_mclks, pre_range_mclks, final_range_mclks;
        uint32_t msrc_dss_tcc_us, pre_range_us, final_range_us;
    };

    uint8_t  rd8(uint8_t reg);
    uint16_t rd16(uint8_t reg);
    void     wr8(uint8_t reg, uint8_t v);
    void     wr16(uint8_t reg, uint16_t v);
    void     rd_multi(uint8_t reg, uint8_t* dst, uint8_t n);
    void     wr_multi(uint8_t reg, const uint8_t* src, uint8_t n);

    bool get_spad_info(uint8_t& count, bool& is_aperture);
    bool single_ref_calibration(uint8_t vhv_init_byte);
    void get_enables(Enables& e);
    void get_timeouts(const Enables& e, Timeouts& t);
    uint8_t get_vcsel_pulse_period(VcselType type);
    uint32_t get_timing_budget_us();
    bool wait_until(uint8_t reg, uint8_t mask, bool want_nonzero);

    i2c_master_dev_handle_t dev_ = nullptr;
    uint8_t  addr_ = 0x29;
    uint8_t  stop_variable_ = 0;
    uint32_t budget_us_ = 0;
    bool     error_ = false;
};

/* =========================================================
 * Module  : vl53l0x (driver)
 * Purpose : See vl53l0x.h. Register sequence follows the Pololu
 *           library / ST API "DataInit + StaticInit +
 *           PerformRefCalibration" in condensed form.
 * ========================================================= */
#include "drivers/vl53l0x.h"
#include "drivers/i2c_bus.h"
#include "core/clock.h"

#include "esp_log.h"

static const char* TAG = "vl53l0x";

namespace {

// ---------------------------------------------------------
// SECTION: Registers
// ---------------------------------------------------------
enum : uint8_t {
    SYSRANGE_START                              = 0x00,
    SYSTEM_SEQUENCE_CONFIG                      = 0x01,
    SYSTEM_INTERRUPT_CONFIG_GPIO                = 0x0A,
    SYSTEM_INTERRUPT_CLEAR                      = 0x0B,
    RESULT_INTERRUPT_STATUS                     = 0x13,
    RESULT_RANGE_STATUS                         = 0x14,
    FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT = 0x44,
    MSRC_CONFIG_TIMEOUT_MACROP                  = 0x46,
    FINAL_RANGE_CONFIG_VALID_PHASE_LOW          = 0x47,
    FINAL_RANGE_CONFIG_VALID_PHASE_HIGH         = 0x48,
    DYNAMIC_SPAD_REF_EN_START_OFFSET            = 0x4F,
    DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD         = 0x4E,
    PRE_RANGE_CONFIG_VCSEL_PERIOD               = 0x50,
    PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI          = 0x51,
    PRE_RANGE_CONFIG_VALID_PHASE_LOW            = 0x56,
    PRE_RANGE_CONFIG_VALID_PHASE_HIGH           = 0x57,
    MSRC_CONFIG_CONTROL                         = 0x60,
    FINAL_RANGE_CONFIG_VCSEL_PERIOD             = 0x70,
    FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI        = 0x71,
    GPIO_HV_MUX_ACTIVE_HIGH                     = 0x84,
    VHV_CONFIG_PAD_SCL_SDA__EXTSUP_HV           = 0x89,
    I2C_SLAVE_DEVICE_ADDRESS                    = 0x8A,
    GLOBAL_CONFIG_SPAD_ENABLES_REF_0            = 0xB0,
    GLOBAL_CONFIG_REF_EN_START_SELECT           = 0xB6,
    IDENTIFICATION_MODEL_ID                     = 0xC0,
    GLOBAL_CONFIG_VCSEL_WIDTH                   = 0x32,
    ALGO_PHASECAL_CONFIG_TIMEOUT                = 0x30,   // page 0
    ALGO_PHASECAL_LIM                           = 0x30,   // page 1
};

constexpr uint32_t IO_TIMEOUT_MS = 500;

// ---------------------------------------------------------
// SECTION: Timing helpers (from ST API)
// ---------------------------------------------------------
uint32_t macro_period_ns(uint8_t vcsel_pclks)
{
    return ((2304UL * vcsel_pclks * 1655UL) + 500UL) / 1000UL;
}
uint32_t mclks_to_us(uint16_t mclks, uint8_t vcsel_pclks)
{
    uint32_t m = macro_period_ns(vcsel_pclks);
    return ((mclks * m) + 500UL) / 1000UL;
}
uint32_t us_to_mclks(uint32_t us, uint8_t vcsel_pclks)
{
    uint32_t m = macro_period_ns(vcsel_pclks);
    return ((us * 1000UL) + (m / 2)) / m;
}
uint16_t decode_timeout(uint16_t reg)
{
    return static_cast<uint16_t>((reg & 0x00FF) << ((reg & 0xFF00) >> 8)) + 1;
}
uint16_t encode_timeout(uint32_t mclks)
{
    if (mclks == 0) return 0;
    uint32_t ls = mclks - 1;
    uint16_t ms = 0;
    while ((ls & 0xFFFFFF00UL) > 0) { ls >>= 1; ms++; }
    return static_cast<uint16_t>((ms << 8) | (ls & 0xFF));
}
uint8_t decode_vcsel(uint8_t reg) { return static_cast<uint8_t>((reg + 1) << 1); }
uint8_t encode_vcsel(uint8_t pclks) { return static_cast<uint8_t>((pclks >> 1) - 1); }

} // namespace

// ---------------------------------------------------------
// SECTION: Register access (errors are latched in error_)
// ---------------------------------------------------------
uint8_t Vl53l0x::rd8(uint8_t reg)
{
    uint8_t v = 0;
    if (i2c_bus::read_regs(dev_, reg, &v, 1) != ESP_OK) error_ = true;
    return v;
}
uint16_t Vl53l0x::rd16(uint8_t reg)
{
    uint8_t b[2] = {};
    if (i2c_bus::read_regs(dev_, reg, b, 2) != ESP_OK) error_ = true;
    return static_cast<uint16_t>((b[0] << 8) | b[1]);
}
void Vl53l0x::wr8(uint8_t reg, uint8_t v)
{
    if (i2c_bus::write_reg(dev_, reg, v) != ESP_OK) error_ = true;
}
void Vl53l0x::wr16(uint8_t reg, uint16_t v)
{
    uint8_t b[3] = { reg, static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v & 0xFF) };
    if (i2c_bus::write_bytes(dev_, b, 3) != ESP_OK) error_ = true;
}
void Vl53l0x::rd_multi(uint8_t reg, uint8_t* dst, uint8_t n)
{
    if (i2c_bus::read_regs(dev_, reg, dst, n) != ESP_OK) error_ = true;
}
void Vl53l0x::wr_multi(uint8_t reg, const uint8_t* src, uint8_t n)
{
    uint8_t b[8];
    b[0] = reg;
    for (uint8_t i = 0; i < n && i < 7; ++i) b[i + 1] = src[i];
    if (i2c_bus::write_bytes(dev_, b, static_cast<size_t>(n) + 1) != ESP_OK) error_ = true;
}

bool Vl53l0x::wait_until(uint8_t reg, uint8_t mask, bool want_nonzero)
{
    uint32_t start = clock_ms::now();
    for (;;) {
        bool nz = (rd8(reg) & mask) != 0;
        if (error_) return false;
        if (nz == want_nonzero) return true;
        if (clock_ms::elapsed(start, IO_TIMEOUT_MS)) return false;
    }
}

// ---------------------------------------------------------
// SECTION: Init (boot only, blocks ~50 ms)
// ---------------------------------------------------------
bool Vl53l0x::init(uint8_t address)
{
    error_ = false;
    addr_ = address;
    if (dev_) { i2c_bus::remove_device(dev_); dev_ = nullptr; }
    dev_ = i2c_bus::add_device(addr_);
    if (!dev_) return false;

    if (rd8(IDENTIFICATION_MODEL_ID) != 0xEE || error_) {
        ESP_LOGE(TAG, "0x%02X: model ID mismatch / no answer", addr_);
        return false;
    }

    // 2.8 V I/O mode (modules with level shifting)
    wr8(VHV_CONFIG_PAD_SCL_SDA__EXTSUP_HV, rd8(VHV_CONFIG_PAD_SCL_SDA__EXTSUP_HV) | 0x01);

    // Standard I2C mode, read stop variable
    wr8(0x88, 0x00);
    wr8(0x80, 0x01); wr8(0xFF, 0x01); wr8(0x00, 0x00);
    stop_variable_ = rd8(0x91);
    wr8(0x00, 0x01); wr8(0xFF, 0x00); wr8(0x80, 0x00);

    // Disable SIGNAL_RATE_MSRC and SIGNAL_RATE_PRE_RANGE limit checks
    wr8(MSRC_CONFIG_CONTROL, rd8(MSRC_CONFIG_CONTROL) | 0x12);
    set_signal_rate_limit(0.25f);
    wr8(SYSTEM_SEQUENCE_CONFIG, 0xFF);

    // --- Reference SPAD setup ---
    uint8_t spad_count = 0;
    bool aperture = false;
    if (!get_spad_info(spad_count, aperture)) {
        ESP_LOGE(TAG, "0x%02X: SPAD info timeout", addr_);
        return false;
    }
    uint8_t map[6];
    rd_multi(GLOBAL_CONFIG_SPAD_ENABLES_REF_0, map, 6);
    wr8(0xFF, 0x01);
    wr8(DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00);
    wr8(DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD, 0x2C);
    wr8(0xFF, 0x00);
    wr8(GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4);

    uint8_t first = aperture ? 12 : 0;
    uint8_t enabled = 0;
    for (uint8_t i = 0; i < 48; ++i) {
        if (i < first || enabled == spad_count) {
            map[i / 8] &= ~(1 << (i % 8));
        } else if ((map[i / 8] >> (i % 8)) & 0x1) {
            enabled++;
        }
    }
    wr_multi(GLOBAL_CONFIG_SPAD_ENABLES_REF_0, map, 6);

    // --- Default tuning settings (ST API) ---
    static const uint8_t TUNING[][2] = {
        {0xFF,0x01},{0x00,0x00},{0xFF,0x00},{0x09,0x00},{0x10,0x00},{0x11,0x00},
        {0x24,0x01},{0x25,0xFF},{0x75,0x00},{0xFF,0x01},{0x4E,0x2C},{0x48,0x00},
        {0x30,0x20},{0xFF,0x00},{0x30,0x09},{0x54,0x00},{0x31,0x04},{0x32,0x03},
        {0x40,0x83},{0x46,0x25},{0x60,0x00},{0x27,0x00},{0x50,0x06},{0x51,0x00},
        {0x52,0x96},{0x56,0x08},{0x57,0x30},{0x61,0x00},{0x62,0x00},{0x64,0x00},
        {0x65,0x00},{0x66,0xA0},{0xFF,0x01},{0x22,0x32},{0x47,0x14},{0x49,0xFF},
        {0x4A,0x00},{0xFF,0x00},{0x7A,0x0A},{0x7B,0x00},{0x78,0x21},{0xFF,0x01},
        {0x23,0x34},{0x42,0x00},{0x44,0xFF},{0x45,0x26},{0x46,0x05},{0x40,0x40},
        {0x0E,0x06},{0x20,0x1A},{0x43,0x40},{0xFF,0x00},{0x34,0x03},{0x35,0x44},
        {0xFF,0x01},{0x31,0x04},{0x4B,0x09},{0x4C,0x05},{0x4D,0x04},{0xFF,0x00},
        {0x44,0x00},{0x45,0x20},{0x47,0x08},{0x48,0x28},{0x67,0x00},{0x70,0x04},
        {0x71,0x01},{0x72,0xFE},{0x76,0x00},{0x77,0x00},{0xFF,0x01},{0x0D,0x01},
        {0xFF,0x00},{0x80,0x01},{0x01,0xF8},{0xFF,0x01},{0x8E,0x01},{0x00,0x01},
        {0xFF,0x00},{0x80,0x00},
    };
    for (const auto& t : TUNING) wr8(t[0], t[1]);

    // Interrupt: new sample ready, active low
    wr8(SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    wr8(GPIO_HV_MUX_ACTIVE_HIGH, rd8(GPIO_HV_MUX_ACTIVE_HIGH) & ~0x10);
    wr8(SYSTEM_INTERRUPT_CLEAR, 0x01);

    budget_us_ = get_timing_budget_us();

    // Disable MSRC and TCC by default
    wr8(SYSTEM_SEQUENCE_CONFIG, 0xE8);
    set_timing_budget_us(budget_us_);

    // --- Reference calibration ---
    wr8(SYSTEM_SEQUENCE_CONFIG, 0x01);
    if (!single_ref_calibration(0x40)) { ESP_LOGE(TAG, "0x%02X: VHV cal failed", addr_); return false; }
    wr8(SYSTEM_SEQUENCE_CONFIG, 0x02);
    if (!single_ref_calibration(0x00)) { ESP_LOGE(TAG, "0x%02X: phase cal failed", addr_); return false; }
    wr8(SYSTEM_SEQUENCE_CONFIG, 0xE8);

    return !error_;
}

bool Vl53l0x::set_address(uint8_t new_address)
{
    wr8(I2C_SLAVE_DEVICE_ADDRESS, new_address & 0x7F);
    if (error_) return false;
    i2c_bus::remove_device(dev_);
    addr_ = new_address;
    dev_ = i2c_bus::add_device(addr_);
    return dev_ != nullptr;
}

// ---------------------------------------------------------
// SECTION: Configuration
// ---------------------------------------------------------
bool Vl53l0x::set_signal_rate_limit(float mcps)
{
    if (mcps < 0 || mcps > 511.99f) return false;
    wr16(FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT, static_cast<uint16_t>(mcps * (1 << 7)));
    return !error_;
}

bool Vl53l0x::get_spad_info(uint8_t& count, bool& is_aperture)
{
    wr8(0x80, 0x01); wr8(0xFF, 0x01); wr8(0x00, 0x00);
    wr8(0xFF, 0x06); wr8(0x83, rd8(0x83) | 0x04);
    wr8(0xFF, 0x07); wr8(0x81, 0x01);
    wr8(0x80, 0x01);
    wr8(0x94, 0x6B); wr8(0x83, 0x00);
    if (!wait_until(0x83, 0xFF, true)) return false;
    wr8(0x83, 0x01);
    uint8_t tmp = rd8(0x92);
    count = tmp & 0x7F;
    is_aperture = (tmp >> 7) & 0x01;
    wr8(0x81, 0x00);
    wr8(0xFF, 0x06); wr8(0x83, rd8(0x83) & ~0x04);
    wr8(0xFF, 0x01); wr8(0x00, 0x01);
    wr8(0xFF, 0x00); wr8(0x80, 0x00);
    return !error_;
}

bool Vl53l0x::single_ref_calibration(uint8_t vhv_init_byte)
{
    wr8(SYSRANGE_START, 0x01 | vhv_init_byte);
    if (!wait_until(RESULT_INTERRUPT_STATUS, 0x07, true)) return false;
    wr8(SYSTEM_INTERRUPT_CLEAR, 0x01);
    wr8(SYSRANGE_START, 0x00);
    return !error_;
}

void Vl53l0x::get_enables(Enables& e)
{
    uint8_t c = rd8(SYSTEM_SEQUENCE_CONFIG);
    e.tcc         = (c >> 4) & 0x1;
    e.dss         = (c >> 3) & 0x1;
    e.msrc        = (c >> 2) & 0x1;
    e.pre_range   = (c >> 6) & 0x1;
    e.final_range = (c >> 7) & 0x1;
}

uint8_t Vl53l0x::get_vcsel_pulse_period(VcselType type)
{
    return decode_vcsel(rd8(type == VcselType::PreRange
                            ? PRE_RANGE_CONFIG_VCSEL_PERIOD
                            : FINAL_RANGE_CONFIG_VCSEL_PERIOD));
}

void Vl53l0x::get_timeouts(const Enables& e, Timeouts& t)
{
    t.pre_range_vcsel_period_pclks = get_vcsel_pulse_period(VcselType::PreRange);
    t.msrc_dss_tcc_mclks = rd8(MSRC_CONFIG_TIMEOUT_MACROP) + 1;
    t.msrc_dss_tcc_us = mclks_to_us(t.msrc_dss_tcc_mclks, t.pre_range_vcsel_period_pclks);

    t.pre_range_mclks = decode_timeout(rd16(PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    t.pre_range_us = mclks_to_us(t.pre_range_mclks, t.pre_range_vcsel_period_pclks);

    t.final_range_vcsel_period_pclks = get_vcsel_pulse_period(VcselType::FinalRange);
    t.final_range_mclks = decode_timeout(rd16(FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    if (e.pre_range) t.final_range_mclks -= t.pre_range_mclks;
    t.final_range_us = mclks_to_us(t.final_range_mclks, t.final_range_vcsel_period_pclks);
}

uint32_t Vl53l0x::get_timing_budget_us()
{
    constexpr uint16_t START = 1910, END = 960, MSRC = 660, TCC = 590,
                       DSS = 690, PRE = 660, FINAL = 550;
    Enables e; Timeouts t;
    get_enables(e);
    get_timeouts(e, t);

    uint32_t b = START + END;
    if (e.tcc) b += t.msrc_dss_tcc_us + TCC;
    if (e.dss) b += 2 * (t.msrc_dss_tcc_us + DSS);
    else if (e.msrc) b += t.msrc_dss_tcc_us + MSRC;
    if (e.pre_range) b += t.pre_range_us + PRE;
    if (e.final_range) b += t.final_range_us + FINAL;
    budget_us_ = b;
    return b;
}

bool Vl53l0x::set_timing_budget_us(uint32_t budget_us)
{
    constexpr uint16_t START = 1910, END = 960, MSRC = 660, TCC = 590,
                       DSS = 690, PRE = 660, FINAL = 550;
    if (budget_us < 20000) return false;

    Enables e; Timeouts t;
    get_enables(e);
    get_timeouts(e, t);

    uint32_t used = START + END;
    if (e.tcc) used += t.msrc_dss_tcc_us + TCC;
    if (e.dss) used += 2 * (t.msrc_dss_tcc_us + DSS);
    else if (e.msrc) used += t.msrc_dss_tcc_us + MSRC;
    if (e.pre_range) used += t.pre_range_us + PRE;

    if (e.final_range) {
        used += FINAL;
        if (used > budget_us) return false;
        uint32_t final_us = budget_us - used;
        uint32_t final_mclks = us_to_mclks(final_us, t.final_range_vcsel_period_pclks);
        if (e.pre_range) final_mclks += t.pre_range_mclks;
        wr16(FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, encode_timeout(final_mclks));
        budget_us_ = budget_us;
    }
    return !error_;
}

bool Vl53l0x::set_vcsel_pulse_period(VcselType type, uint8_t period)
{
    uint8_t reg = encode_vcsel(period);
    Enables e; Timeouts t;
    get_enables(e);
    get_timeouts(e, t);

    if (type == VcselType::PreRange) {
        switch (period) {
            case 12: wr8(PRE_RANGE_CONFIG_VALID_PHASE_HIGH, 0x18); break;
            case 14: wr8(PRE_RANGE_CONFIG_VALID_PHASE_HIGH, 0x30); break;
            case 16: wr8(PRE_RANGE_CONFIG_VALID_PHASE_HIGH, 0x40); break;
            case 18: wr8(PRE_RANGE_CONFIG_VALID_PHASE_HIGH, 0x50); break;
            default: return false;
        }
        wr8(PRE_RANGE_CONFIG_VALID_PHASE_LOW, 0x08);
        wr8(PRE_RANGE_CONFIG_VCSEL_PERIOD, reg);

        wr16(PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI,
             encode_timeout(us_to_mclks(t.pre_range_us, period)));

        uint32_t msrc = us_to_mclks(t.msrc_dss_tcc_us, period);
        wr8(MSRC_CONFIG_TIMEOUT_MACROP, (msrc > 256) ? 255 : static_cast<uint8_t>(msrc - 1));
    } else {
        uint8_t ph_hi, width, cal_to, lim;
        switch (period) {
            case 8:  ph_hi = 0x10; width = 0x02; cal_to = 0x0C; lim = 0x30; break;
            case 10: ph_hi = 0x28; width = 0x03; cal_to = 0x09; lim = 0x20; break;
            case 12: ph_hi = 0x38; width = 0x03; cal_to = 0x08; lim = 0x20; break;
            case 14: ph_hi = 0x48; width = 0x03; cal_to = 0x07; lim = 0x20; break;
            default: return false;
        }
        wr8(FINAL_RANGE_CONFIG_VALID_PHASE_HIGH, ph_hi);
        wr8(FINAL_RANGE_CONFIG_VALID_PHASE_LOW, 0x08);
        wr8(GLOBAL_CONFIG_VCSEL_WIDTH, width);
        wr8(ALGO_PHASECAL_CONFIG_TIMEOUT, cal_to);
        wr8(0xFF, 0x01);
        wr8(ALGO_PHASECAL_LIM, lim);
        wr8(0xFF, 0x00);
        wr8(FINAL_RANGE_CONFIG_VCSEL_PERIOD, reg);

        uint32_t final_mclks = us_to_mclks(t.final_range_us, period);
        if (e.pre_range) final_mclks += t.pre_range_mclks;
        wr16(FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, encode_timeout(final_mclks));
    }

    set_timing_budget_us(budget_us_);

    uint8_t seq = rd8(SYSTEM_SEQUENCE_CONFIG);
    wr8(SYSTEM_SEQUENCE_CONFIG, 0x02);
    single_ref_calibration(0x00);
    wr8(SYSTEM_SEQUENCE_CONFIG, seq);
    return !error_;
}

// ---------------------------------------------------------
// SECTION: Ranging
// ---------------------------------------------------------
bool Vl53l0x::start_continuous()
{
    wr8(0x80, 0x01); wr8(0xFF, 0x01); wr8(0x00, 0x00);
    wr8(0x91, stop_variable_);
    wr8(0x00, 0x01); wr8(0xFF, 0x00); wr8(0x80, 0x00);
    wr8(SYSRANGE_START, 0x02);   // back-to-back mode
    return !error_;
}

bool Vl53l0x::stop_continuous()
{
    wr8(SYSRANGE_START, 0x01);
    wr8(0xFF, 0x01); wr8(0x00, 0x00); wr8(0x91, 0x00);
    wr8(0x00, 0x01); wr8(0xFF, 0x00);
    return !error_;
}

bool Vl53l0x::try_read(uint16_t& mm)
{
    error_ = false;
    uint8_t status = rd8(RESULT_INTERRUPT_STATUS);
    if (error_ || (status & 0x07) == 0) return false;   // not ready (or I2C error)
    mm = rd16(RESULT_RANGE_STATUS + 10);
    wr8(SYSTEM_INTERRUPT_CLEAR, 0x01);
    return !error_;
}

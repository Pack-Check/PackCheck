/* =========================================================
 * Module  : fuel_gauge (driver)
 * Purpose : MAX1704x register access. See fuel_gauge.h.
 * ========================================================= */
#include "drivers/fuel_gauge.h"
#include "drivers/i2c_bus.h"

#include "esp_log.h"

static const char* TAG = "fuel_gauge";

namespace {

constexpr uint8_t ADDRESS     = 0x36;
constexpr uint8_t REG_VCELL   = 0x02;
constexpr uint8_t REG_SOC     = 0x04;
constexpr uint8_t REG_MODE    = 0x06;
constexpr uint8_t REG_VERSION = 0x08;
constexpr uint8_t REG_CONFIG  = 0x0C;

i2c_master_dev_handle_t s_dev = nullptr;
bool s_ok = false;

bool read16(uint8_t reg, uint16_t& out)
{
    uint8_t b[2];
    if (i2c_bus::read_regs(s_dev, reg, b, 2) != ESP_OK) return false;
    out = static_cast<uint16_t>((b[0] << 8) | b[1]);   // MSB first
    return true;
}

} // namespace

namespace fuel_gauge {

bool init()
{
    s_ok = false;
    if (!i2c_bus::probe(ADDRESS, i2c_bus::Bus::Gauge)) {
        ESP_LOGE(TAG, "Not found at 0x%02X", ADDRESS);
        return false;
    }
    if (!s_dev) s_dev = i2c_bus::add_device(ADDRESS, i2c_bus::Bus::Gauge);
    if (!s_dev) return false;

    Raw r{};
    if (!read_raw(r)) {
        ESP_LOGE(TAG, "First read failed");
        return false;
    }
    ESP_LOGI(TAG, "Found %s (VERSION=0x%04X CONFIG=0x%04X)",
             chip_name(r.version), r.version, r.config);
    s_ok = true;
    return true;
}

bool is_ok() { return s_ok; }

bool read_raw(Raw& out)
{
    bool ok = read16(REG_VCELL, out.vcell)
           && read16(REG_SOC, out.soc)
           && read16(REG_VERSION, out.version)
           && read16(REG_CONFIG, out.config);
    s_ok = ok;
    return ok;
}

float volts(uint16_t vcell)       { return vcell * 0.000078125f; }
float soc_percent(uint16_t soc)   { return (soc >> 8) + (soc & 0xFF) / 256.0f; }

const char* chip_name(uint16_t version)
{
    // Datasheets: MAX17043 VERSION = 0x0002/0x0003, MAX17048 = 0x001x
    if (version == 0x0002 || version == 0x0003) return "MAX17043";
    if ((version & 0xFFF0) == 0x0010)          return "MAX17048";
    return "unknown/clone";
}

bool quick_start()
{
    // MODE is a 16-bit register: send address + 2 data bytes in one transfer.
    uint8_t buf[3] = { REG_MODE, 0x40, 0x00 };   // MODE = 0x4000 = quick-start
    return i2c_bus::write_bytes(s_dev, buf, sizeof(buf)) == ESP_OK;
}

} // namespace fuel_gauge

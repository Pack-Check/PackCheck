/* =========================================================
 * Module  : i2c_bus (driver)
 * Purpose : Sensor and fuel gauge I2C buses. See i2c_bus.h.
 * ========================================================= */
#include "drivers/i2c_bus.h"
#include "board/board_pins.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "i2c";

namespace {

constexpr uint32_t BUS_SPEED_HZ = 300000;   // v1 used 300 kHz
constexpr int      TIMEOUT_MS   = 50;
constexpr uint8_t  GAUGE_ADDRESS = 0x36;

i2c_master_bus_handle_t s_bus = nullptr;         // sensors
i2c_master_bus_handle_t s_gauge_bus = nullptr;   // fuel gauge

i2c_master_bus_handle_t handle(i2c_bus::Bus bus)
{
    return bus == i2c_bus::Bus::Gauge ? s_gauge_bus : s_bus;
}

// nullptr on failure
i2c_master_bus_handle_t create_bus(const char* name, i2c_port_num_t port,
                                   gpio_num_t sda, gpio_num_t scl)
{
    i2c_master_bus_config_t cfg = {};
    cfg.i2c_port                     = port;
    cfg.sda_io_num                   = sda;
    cfg.scl_io_num                   = scl;
    cfg.clk_source                   = I2C_CLK_SRC_DEFAULT;
    cfg.glitch_ignore_cnt            = 7;
    cfg.flags.enable_internal_pullup = true;   // modules also have their own

    i2c_master_bus_handle_t bus = nullptr;
    esp_err_t err = i2c_new_master_bus(&cfg, &bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "%s bus init failed: %s", name, esp_err_to_name(err));
        return nullptr;
    }
    ESP_LOGI(TAG, "%s bus ready (SDA=%d SCL=%d, %lu kHz)", name, (int)sda, (int)scl,
             (unsigned long)(BUS_SPEED_HZ / 1000));
    return bus;
}

// ---------------------------------------------------------
// SECTION: TOF shutdown lines
// Handles: keep both VL53L0X off so they don't share 0x29
// ---------------------------------------------------------
void hold_tofs_in_shutdown()
{
    gpio_config_t cfg = {};
    cfg.pin_bit_mask = (1ULL << pins::TOF1_XSHUT) | (1ULL << pins::TOF2_XSHUT);
    cfg.mode         = GPIO_MODE_OUTPUT;
    cfg.pull_up_en   = GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type    = GPIO_INTR_DISABLE;
    gpio_config(&cfg);
    gpio_set_level(pins::TOF1_XSHUT, 0);
    gpio_set_level(pins::TOF2_XSHUT, 0);
}

const char* guess_device(uint8_t addr)
{
    switch (addr) {
        case 0x68: return "MPU6050";
        case 0x69: return "MPU6050 (AD0 high)";
        case GAUGE_ADDRESS: return "fuel gauge (must be on the gauge bus)";
        case 0x29: return "VL53L0X (default address)";
        case 0x30: return "VL53L0X (TOF1 re-addressed)";
        default:   return "unknown";
    }
}

} // namespace

namespace i2c_bus {

// ---------------------------------------------------------
// SECTION: Init
// ---------------------------------------------------------
bool init()
{
    hold_tofs_in_shutdown();
    vTaskDelay(pdMS_TO_TICKS(10));   // one-time, at boot only

    s_bus = create_bus("Sensor", I2C_NUM_0, pins::I2C_SDA, pins::I2C_SCL);
    s_gauge_bus = create_bus("Gauge", I2C_NUM_1, pins::GAUGE_SDA, pins::GAUGE_SCL);
    return s_bus != nullptr;
}

i2c_master_dev_handle_t add_device(uint8_t address, Bus bus)
{
    i2c_master_bus_handle_t b = handle(bus);
    if (!b) return nullptr;

    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address  = address;
    dev.scl_speed_hz    = BUS_SPEED_HZ;

    i2c_master_dev_handle_t h = nullptr;
    if (i2c_master_bus_add_device(b, &dev, &h) != ESP_OK) {
        ESP_LOGE(TAG, "add_device 0x%02X failed", address);
        return nullptr;
    }
    return h;
}

void remove_device(i2c_master_dev_handle_t dev)
{
    if (dev) i2c_master_bus_rm_device(dev);
}

bool probe(uint8_t address, Bus bus)
{
    i2c_master_bus_handle_t b = handle(bus);
    return b && i2c_master_probe(b, address, TIMEOUT_MS) == ESP_OK;
}

// ---------------------------------------------------------
// SECTION: Boot scan (diagnostic)
// ---------------------------------------------------------
void scan_and_log()
{
    if (probe(GAUGE_ADDRESS, Bus::Gauge))
        ESP_LOGI(TAG, "Gauge bus: found 0x%02X  fuel gauge", GAUGE_ADDRESS);
    else
        ESP_LOGW(TAG, "Gauge bus: fuel gauge not found (SDA=%d SCL=%d)",
                 (int)pins::GAUGE_SDA, (int)pins::GAUGE_SCL);

    if (!s_bus) return;
    int found = 0;
    for (uint8_t a = 0x08; a < 0x78; ++a) {
        if (probe(a)) {
            ESP_LOGI(TAG, "  found 0x%02X  %s", a, guess_device(a));
            ++found;
        }
    }
    if (found == 0) {
        ESP_LOGW(TAG, "Sensor bus: no devices found: check SDA/SCL wiring, power and GND");
    } else {
        ESP_LOGI(TAG, "Sensor bus scan done: %d device(s)", found);
    }
}

// ---------------------------------------------------------
// SECTION: Register access
// ---------------------------------------------------------
esp_err_t write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value)
{
    if (!dev) return ESP_ERR_INVALID_STATE;
    uint8_t buf[2] = { reg, value };
    return i2c_master_transmit(dev, buf, sizeof(buf), TIMEOUT_MS);
}

esp_err_t write_bytes(i2c_master_dev_handle_t dev, const uint8_t* data, size_t len)
{
    if (!dev) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit(dev, data, len, TIMEOUT_MS);
}

esp_err_t read_regs(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t* out, size_t len)
{
    if (!dev) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit_receive(dev, &reg, 1, out, len, TIMEOUT_MS);
}

} // namespace i2c_bus

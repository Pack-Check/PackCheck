/* =========================================================
 * Module  : mpu6050 (driver)
 * Purpose : Register-level MPU6050 driver. See mpu6050.h.
 * ========================================================= */
#include "drivers/mpu6050.h"
#include "drivers/i2c_bus.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "mpu6050";

namespace {

// ---------------------------------------------------------
// SECTION: Registers (MPU-6000/6050 register map)
// ---------------------------------------------------------
constexpr uint8_t ADDRESS        = 0x68;
constexpr uint8_t REG_SMPLRT_DIV = 0x19;
constexpr uint8_t REG_CONFIG     = 0x1A;
constexpr uint8_t REG_GYRO_CFG   = 0x1B;
constexpr uint8_t REG_ACCEL_CFG  = 0x1C;
constexpr uint8_t REG_ACCEL_OUT  = 0x3B;   // 14 bytes: accel, temp, gyro
constexpr uint8_t REG_MOT_THR    = 0x1F;   // 1 LSB = 2 mg
constexpr uint8_t REG_MOT_DUR    = 0x20;   // 1 LSB = 1 ms
constexpr uint8_t REG_INT_PIN    = 0x37;
constexpr uint8_t REG_INT_ENABLE = 0x38;
constexpr uint8_t REG_INT_STATUS = 0x3A;
constexpr uint8_t REG_MOT_DETECT = 0x69;
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
constexpr uint8_t REG_PWR_MGMT_2 = 0x6C;
constexpr uint8_t REG_WHO_AM_I   = 0x75;

constexpr uint8_t PWR_CLK_PLL_X  = 0x01;   // awake, gyro-X PLL clock (stable)
constexpr uint8_t PWR_SLEEP      = 0x40;
constexpr uint8_t PWR_RESET      = 0x80;

constexpr uint8_t PWR_CYCLE_TEMP_OFF = 0x28;   // CYCLE=1, TEMP_DIS=1, internal clock
constexpr uint8_t PWR2_LP_20HZ_GYRO_OFF = (2 << 6) | 0x07;   // wake 20 Hz, gyros standby
constexpr uint8_t INT_LATCH_HIGH = 0x20;   // active HIGH, push-pull, latched until INT_STATUS read
constexpr uint8_t INT_MOTION     = 0x40;
constexpr uint8_t ACCEL_HPF_5HZ  = 0x01;   // high-pass for motion detection (removes gravity)

constexpr uint8_t DLPF_21HZ      = 0x04;   // accel 21 Hz / gyro 20 Hz (v1)
constexpr uint8_t ACCEL_2G       = 0x00;
constexpr uint8_t GYRO_250DPS    = 0x00;

constexpr float ACCEL_LSB_PER_G   = 16384.0f;
constexpr float GYRO_LSB_PER_DPS  = 131.0f;
constexpr float G_TO_MS2          = 9.80665f;

i2c_master_dev_handle_t s_dev = nullptr;
bool s_ok = false;

int16_t be16(const uint8_t* p) { return static_cast<int16_t>((p[0] << 8) | p[1]); }

bool configure()
{
    bool ok = true;
    ok &= i2c_bus::write_reg(s_dev, REG_PWR_MGMT_1, PWR_CLK_PLL_X) == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_CONFIG,     DLPF_21HZ)     == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_SMPLRT_DIV, 9)             == ESP_OK;  // 1 kHz/(1+9) = 100 Hz
    ok &= i2c_bus::write_reg(s_dev, REG_GYRO_CFG,   GYRO_250DPS)   == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_ACCEL_CFG,  ACCEL_2G)      == ESP_OK;
    return ok;
}

} // namespace

namespace mpu6050 {

// ---------------------------------------------------------
// SECTION: Init
// ---------------------------------------------------------
bool init()
{
    s_ok = false;

    if (!i2c_bus::probe(ADDRESS)) {
        ESP_LOGE(TAG, "Not found at 0x%02X", ADDRESS);
        return false;
    }
    if (!s_dev) s_dev = i2c_bus::add_device(ADDRESS);
    if (!s_dev) return false;

    // Clean start: reset, wait, then configure.
    i2c_bus::write_reg(s_dev, REG_PWR_MGMT_1, PWR_RESET);
    vTaskDelay(pdMS_TO_TICKS(100));   // datasheet reset time; boot only

    uint8_t who = 0;
    if (i2c_bus::read_regs(s_dev, REG_WHO_AM_I, &who, 1) != ESP_OK) {
        ESP_LOGE(TAG, "WHO_AM_I read failed");
        return false;
    }
    if (who != 0x68) {
        // Many clone modules report 0x70/0x72/0x98 but work the same.
        ESP_LOGW(TAG, "WHO_AM_I = 0x%02X (expected 0x68, likely a clone; continuing)", who);
    }

    if (!configure()) {
        ESP_LOGE(TAG, "Configuration write failed");
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(50));    // let the filter settle; boot only

    s_ok = true;
    ESP_LOGI(TAG, "Ready (WHO_AM_I 0x%02X, +/-2 g, +/-250 dps, 21 Hz LPF, 100 Hz)", who);
    return true;
}

bool is_ok() { return s_ok; }

// ---------------------------------------------------------
// SECTION: Reading (one burst = consistent sample)
// ---------------------------------------------------------
bool read(Sample& out)
{
    uint8_t raw[14];
    if (i2c_bus::read_regs(s_dev, REG_ACCEL_OUT, raw, sizeof(raw)) != ESP_OK) {
        s_ok = false;
        return false;
    }
    s_ok = true;

    constexpr float A = G_TO_MS2 / ACCEL_LSB_PER_G;
    constexpr float G = 1.0f / GYRO_LSB_PER_DPS;

    out.ax = be16(&raw[0])  * A;
    out.ay = be16(&raw[2])  * A;
    out.az = be16(&raw[4])  * A;
    // raw[6..7] = temperature (unused)
    out.gx = be16(&raw[8])  * G;
    out.gy = be16(&raw[10]) * G;
    out.gz = be16(&raw[12]) * G;
    return true;
}

// ---------------------------------------------------------
// SECTION: Power
// ---------------------------------------------------------
bool sleep()
{
    return i2c_bus::write_reg(s_dev, REG_PWR_MGMT_1, PWR_SLEEP) == ESP_OK;
}

bool wake()
{
    return i2c_bus::write_reg(s_dev, REG_PWR_MGMT_1, PWR_CLK_PLL_X) == ESP_OK;
}

// ---------------------------------------------------------
// SECTION: Wake-on-motion (low power)
// ---------------------------------------------------------
bool clear_interrupt()
{
    uint8_t st = 0;
    return s_dev && i2c_bus::read_regs(s_dev, REG_INT_STATUS, &st, 1) == ESP_OK;
}

bool motion_wake_enter(int threshold_mg)
{
    if (!s_dev) return false;
    int thr = threshold_mg / 2;
    if (thr < 1) thr = 1;
    if (thr > 255) thr = 255;
    bool ok = true;
    ok &= i2c_bus::write_reg(s_dev, REG_PWR_MGMT_1, 0x00)            == ESP_OK;  // awake, internal clock
    ok &= i2c_bus::write_reg(s_dev, REG_PWR_MGMT_2, 0x00)            == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_ACCEL_CFG,  ACCEL_2G | ACCEL_HPF_5HZ) == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_MOT_THR,    (uint8_t)thr)    == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_MOT_DUR,    1)               == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_MOT_DETECT, 0x15)            == ESP_OK;  // accel on-delay + counters
    ok &= i2c_bus::write_reg(s_dev, REG_INT_PIN,    INT_LATCH_HIGH)  == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_INT_ENABLE, INT_MOTION)      == ESP_OK;
    vTaskDelay(pdMS_TO_TICKS(50));          // high-pass filter settles (avoids a false first INT)
    ok &= i2c_bus::write_reg(s_dev, REG_PWR_MGMT_2, PWR2_LP_20HZ_GYRO_OFF) == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_PWR_MGMT_1, PWR_CYCLE_TEMP_OFF)    == ESP_OK;
    vTaskDelay(pdMS_TO_TICKS(60));
    ok &= clear_interrupt();
    if (!ok) ESP_LOGE(TAG, "Wake-on-motion setup failed");
    return ok;
}

bool motion_wake_exit()
{
    if (!s_dev) return false;
    bool ok = true;
    ok &= i2c_bus::write_reg(s_dev, REG_INT_ENABLE, 0x00) == ESP_OK;
    ok &= i2c_bus::write_reg(s_dev, REG_PWR_MGMT_2, 0x00) == ESP_OK;   // gyros on
    ok &= clear_interrupt();
    ok &= configure();                                                // normal mode (HPF off)
    if (!ok) ESP_LOGE(TAG, "Back to normal mode failed");
    s_ok = ok;
    return ok;
}

} // namespace mpu6050

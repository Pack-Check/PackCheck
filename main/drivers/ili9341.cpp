/* =========================================================
 * Module  : ili9341 (driver)
 * Purpose : See ili9341.h.
 * ========================================================= */
#include "drivers/ili9341.h"
#include "board/board_pins.h"

#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "ili9341";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
// 40 MHz works on short wires. If the picture shows stripes or
// wrong colours on long jumper wires, drop to 20 MHz.
constexpr int  SPI_CLOCK_HZ = 40 * 1000 * 1000;
constexpr auto SPI_HOST_ID  = SPI2_HOST;   // GPIO 10/11/12 are its native pins

// v1 used a 5-command init (reset, sleep out, RGB565, rotation,
// on). The full vendor sequence below sets proper voltages and
// gamma (better contrast). If the screen ever stays white, set
// this to true to go back to the v1 sequence.
constexpr bool MINIMAL_INIT = false;

constexpr uint8_t MADCTL = 0x48;   // portrait, BGR panel (same as v1)

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
spi_device_handle_t s_dev = nullptr;
bool s_powered = false;

const gpio_num_t SIGNAL_PINS[] = {
    pins::TFT_MOSI, pins::TFT_SCLK, pins::TFT_CS, pins::TFT_DC, pins::TFT_RST
};

void wait_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

// All TFT signal pins as outputs driven LOW (safe while unpowered).
void pins_low()
{
    for (gpio_num_t p : SIGNAL_PINS) {
        gpio_reset_pin(p);
        gpio_set_pull_mode(p, GPIO_FLOATING);    // reset enables a pull-up
        gpio_set_direction(p, GPIO_MODE_OUTPUT);
        gpio_set_level(p, 0);
    }
}

// ---------------------------------------------------------
// SECTION: Low-level SPI
// ---------------------------------------------------------
bool send(const void* data, size_t len, bool is_data)
{
    if (len == 0) return true;
    gpio_set_level(pins::TFT_DC, is_data ? 1 : 0);
    spi_transaction_t t = {};
    t.length = len * 8;
    if (len <= 4) {
        t.flags = SPI_TRANS_USE_TXDATA;
        for (size_t i = 0; i < len; i++) t.tx_data[i] = static_cast<const uint8_t*>(data)[i];
        return spi_device_polling_transmit(s_dev, &t) == ESP_OK;
    }
    t.tx_buffer = data;
    return spi_device_transmit(s_dev, &t) == ESP_OK;
}

bool cmd(uint8_t c, const uint8_t* data = nullptr, size_t len = 0)
{
    return send(&c, 1, false) && send(data, len, true);
}

// ---------------------------------------------------------
// SECTION: Panel init sequence
// Format: command, data length, data... ; 0xFF ends the list.
// ---------------------------------------------------------
const uint8_t INIT_FULL[] = {
    0xEF, 3, 0x03, 0x80, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,              // power control B
    0xED, 4, 0x64, 0x03, 0x12, 0x81,        // power on sequence
    0xE8, 3, 0x85, 0x00, 0x78,              // driver timing A
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,  // power control A
    0xF7, 1, 0x20,                          // pump ratio
    0xEA, 2, 0x00, 0x00,                    // driver timing B
    0xC0, 1, 0x23,                          // power control 1
    0xC1, 1, 0x10,                          // power control 2
    0xC5, 2, 0x3E, 0x28,                    // VCOM 1
    0xC7, 1, 0x86,                          // VCOM 2
    0x36, 1, MADCTL,                        // rotation / colour order
    0x3A, 1, 0x55,                          // 16 bit per pixel
    0xB1, 2, 0x00, 0x18,                    // frame rate 79 Hz
    0xB6, 3, 0x08, 0x82, 0x27,              // display function
    0xF2, 1, 0x00,                          // 3-gamma off
    0x26, 1, 0x01,                          // gamma curve 1
    0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
              0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
    0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
              0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
    0xFF
};

const uint8_t INIT_MINIMAL[] = {   // v1
    0x3A, 1, 0x55,
    0x36, 1, MADCTL,
    0xFF
};

bool run_init_list(const uint8_t* p)
{
    while (*p != 0xFF) {
        uint8_t c = p[0], n = p[1];
        if (!cmd(c, p + 2, n)) return false;
        p += 2 + n;
    }
    return true;
}

} // namespace

namespace ili9341 {

// ---------------------------------------------------------
// SECTION: Power
// ---------------------------------------------------------
bool init()
{
    gpio_reset_pin(pins::DISPLAY_POWER);
    gpio_set_pull_mode(pins::DISPLAY_POWER, GPIO_FLOATING);
    gpio_set_direction(pins::DISPLAY_POWER, GPIO_MODE_OUTPUT);
    gpio_set_level(pins::DISPLAY_POWER, 0);
    pins_low();
    s_powered = false;
    ESP_LOGI(TAG, "Ready (power OFF, SPI %d MHz)", SPI_CLOCK_HZ / 1000000);
    return true;
}

bool power_on()
{
    if (s_powered) return true;

    gpio_set_level(pins::DISPLAY_POWER, 1);
    wait_ms(50);                                  // supply settles

    spi_bus_config_t bus = {};
    bus.mosi_io_num     = pins::TFT_MOSI;
    bus.miso_io_num     = -1;
    bus.sclk_io_num     = pins::TFT_SCLK;
    bus.quadwp_io_num   = -1;
    bus.quadhd_io_num   = -1;
    bus.max_transfer_sz = MAX_WRITE_BYTES;
    esp_err_t e = spi_bus_initialize(SPI_HOST_ID, &bus, SPI_DMA_CH_AUTO);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(e));
        power_off();
        return false;
    }

    spi_device_interface_config_t dev = {};
    dev.clock_speed_hz = SPI_CLOCK_HZ;
    dev.mode           = 0;
    dev.spics_io_num   = pins::TFT_CS;
    dev.queue_size     = 2;
    e = spi_bus_add_device(SPI_HOST_ID, &dev, &s_dev);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "SPI device add failed: %s", esp_err_to_name(e));
        spi_bus_free(SPI_HOST_ID);
        power_off();
        return false;
    }
    s_powered = true;   // from here power_off() must clean up the bus

    // Hardware reset (same timing as v1)
    gpio_set_level(pins::TFT_DC, 1);
    gpio_set_level(pins::TFT_RST, 1);  wait_ms(5);
    gpio_set_level(pins::TFT_RST, 0);  wait_ms(20);
    gpio_set_level(pins::TFT_RST, 1);  wait_ms(150);

    bool ok = cmd(0x01);                          // software reset
    wait_ms(120);
    ok = ok && run_init_list(MINIMAL_INIT ? INIT_MINIMAL : INIT_FULL);
    ok = ok && cmd(0x11);                         // sleep out
    wait_ms(120);
    if (!ok) {
        ESP_LOGE(TAG, "Panel init failed");
        power_off();
        return false;
    }
    ESP_LOGI(TAG, "Powered on");
    return true;
}

void display_on()
{
    if (s_powered) cmd(0x29);
}

void power_off()
{
    if (s_dev) {
        cmd(0x28);                                // display off
        spi_bus_remove_device(s_dev);
        s_dev = nullptr;
        spi_bus_free(SPI_HOST_ID);
    }
    pins_low();                                   // no current into the panel
    gpio_set_level(pins::DISPLAY_POWER, 0);
    if (s_powered) ESP_LOGI(TAG, "Powered off");
    s_powered = false;
}

bool is_powered() { return s_powered; }

// ---------------------------------------------------------
// SECTION: Pixel writes
// ---------------------------------------------------------
bool write_area(int x, int y, int w, int h, const uint16_t* px)
{
    if (!s_powered || w <= 0 || h <= 0) return false;
    int x1 = x + w - 1, y1 = y + h - 1;
    uint8_t col[4] = { uint8_t(x >> 8), uint8_t(x), uint8_t(x1 >> 8), uint8_t(x1) };
    uint8_t row[4] = { uint8_t(y >> 8), uint8_t(y), uint8_t(y1 >> 8), uint8_t(y1) };
    return cmd(0x2A, col, 4) && cmd(0x2B, row, 4) &&
           cmd(0x2C, reinterpret_cast<const uint8_t*>(px), size_t(w) * h * 2);
}

} // namespace ili9341

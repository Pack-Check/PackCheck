/* =========================================================
 * Module  : power (core)
 * Purpose : Automatic light sleep + wake sources. See power.h.
 * ========================================================= */
#include "core/power.h"
#include "board/board_pins.h"

#include <atomic>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/uart_wakeup.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char* TAG = "power";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr int CPU_MAX_MHZ = 160;
constexpr int CPU_MIN_MHZ = 80;     // keeps the 80 MHz bus clock fixed (UART/I2C/SPI timing)
constexpr int UART_WAKE_EDGES = 3;  // console: wake after a few RX edges

// Buttons wake on LOW, the motion sensor on HIGH
struct WakePin { gpio_num_t pin; gpio_int_type_t level; uint32_t flag; };
constexpr WakePin WAKE_PINS[] = {
    { pins::BTN_ACCEPT,         GPIO_INTR_LOW_LEVEL,  power::WAKE_BUTTON },
    { pins::BTN_DISPLAY_WAKE,   GPIO_INTR_LOW_LEVEL,  power::WAKE_BUTTON },
    { pins::BTN_WIFI_SETUP,     GPIO_INTR_LOW_LEVEL,  power::WAKE_BUTTON },
    { pins::BTN_CALIBRATION,    GPIO_INTR_LOW_LEVEL,  power::WAKE_BUTTON },
    { pins::BTN_CALIBRATION_PG, GPIO_INTR_LOW_LEVEL,  power::WAKE_BUTTON },
    { pins::MPU_INT,            GPIO_INTR_HIGH_LEVEL, power::WAKE_MOTION },
};

// Every pin whose level must survive light sleep
constexpr gpio_num_t HOLD_PINS[] = {
    pins::I2C_SDA, pins::I2C_SCL, pins::GAUGE_SDA, pins::GAUGE_SCL,
    pins::TOF1_XSHUT, pins::TOF2_XSHUT,
    pins::BTN_ACCEPT, pins::BTN_WIFI_SETUP, pins::BTN_DISPLAY_WAKE,
    pins::BTN_CALIBRATION, pins::BTN_CALIBRATION_PG,
    pins::BUZZER, pins::DISPLAY_POWER,
    pins::TFT_MOSI, pins::TFT_SCLK, pins::TFT_CS, pins::TFT_DC, pins::TFT_RST,
    pins::MPU_INT,
};

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
bool               s_supported = false;
esp_pm_lock_handle_t s_busy = nullptr;    // held = CPU must not sleep
std::atomic<bool>  s_allowed{false};
std::atomic<bool>  s_stay{false};
std::atomic<uint32_t> s_flags{0};
TaskHandle_t       s_task = nullptr;

void IRAM_ATTR on_wake_pin(void* arg)
{
    const WakePin* w = static_cast<const WakePin*>(arg);
    gpio_intr_disable(w->pin);               // level interrupt: fire once
    s_flags.fetch_or(w->flag);
    BaseType_t hp = pdFALSE;
    if (s_task) vTaskNotifyGiveFromISR(s_task, &hp);
    portYIELD_FROM_ISR(hp);
}

void apply()
{
    if (!s_busy) return;
    bool sleep = s_allowed && !s_stay;
    static bool held = true;                 // the lock starts acquired (see init)
    if (sleep && held)        { esp_pm_lock_release(s_busy); held = false; }
    else if (!sleep && !held) { esp_pm_lock_acquire(s_busy); held = true; }
}

} // namespace

namespace power {

// ---------------------------------------------------------
// SECTION: Init
// ---------------------------------------------------------
bool init()
{
    // Pins keep their normal configuration while the CPU sleeps
    for (gpio_num_t p : HOLD_PINS) gpio_sleep_sel_dis(p);

    // Motion sensor interrupt pin (push-pull from the MPU; pull-down if unplugged)
    gpio_config_t io = {};
    io.pin_bit_mask = 1ULL << pins::MPU_INT;
    io.mode = GPIO_MODE_INPUT;
    io.pull_down_en = GPIO_PULLDOWN_ENABLE;
    io.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&io);

    // Wake interrupts (installed disarmed; armed only while IDLE)
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "GPIO ISR service failed (%s)", esp_err_to_name(err));
    }
    for (const WakePin& w : WAKE_PINS) {
        gpio_wakeup_enable(w.pin, w.level);
        gpio_intr_disable(w.pin);
        gpio_isr_handler_add(w.pin, on_wake_pin, const_cast<WakePin*>(&w));
    }

#if CONFIG_PM_ENABLE
    esp_pm_config_t cfg = {};
    cfg.max_freq_mhz = CPU_MAX_MHZ;
    cfg.min_freq_mhz = CPU_MIN_MHZ;
    cfg.light_sleep_enable = true;
    err = esp_pm_configure(&cfg);
    if (err == ESP_OK) {
        esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "cart-busy", &s_busy);
        esp_pm_lock_acquire(s_busy);         // awake until the app says otherwise
        esp_sleep_enable_gpio_wakeup();
        uart_wakeup_cfg_t uw = {};
        uw.wakeup_mode = UART_WK_MODE_ACTIVE_THRESH;     // a few RX edges wake the chip
        uw.rx_edge_threshold = UART_WAKE_EDGES;
        uart_wakeup_setup((uart_port_t)CONFIG_ESP_CONSOLE_UART_NUM, &uw);
        esp_sleep_enable_uart_wakeup(CONFIG_ESP_CONSOLE_UART_NUM);
        s_supported = true;
        ESP_LOGI(TAG, "Ready (light sleep when idle, CPU %d-%d MHz, wake: buttons, motion GPIO%d, console, MQTT)",
                 CPU_MIN_MHZ, CPU_MAX_MHZ, (int)pins::MPU_INT);
    } else {
        ESP_LOGW(TAG, "Power management not available (%s): CPU never sleeps",
                 esp_err_to_name(err));
    }
#else
    ESP_LOGW(TAG, "CONFIG_PM_ENABLE is off in sdkconfig: CPU never sleeps "
                  "(delete sdkconfig and rebuild to apply sdkconfig.defaults)");
#endif
    return true;
}

void set_app_task(TaskHandle_t t) { s_task = t; }

// ---------------------------------------------------------
// SECTION: Sleep permission
// ---------------------------------------------------------
void allow_sleep(bool allow) { s_allowed = allow; apply(); }
bool sleep_allowed()         { return s_supported && s_allowed && !s_stay; }

void set_stay_awake(bool on)
{
    s_stay = on;
    apply();
    ESP_LOGI(TAG, "%s", on ? "Stay awake ON (testing): CPU never sleeps"
                           : "Stay awake OFF: CPU sleeps when the cart is idle");
}
bool stay_awake() { return s_stay; }
bool supported()  { return s_supported; }

// ---------------------------------------------------------
// SECTION: Wake interrupts
// ---------------------------------------------------------
void arm_wake(bool on)
{
    if (on) {
        // Re-apply every time: drivers' gpio_config() resets the interrupt
        // type, and a level type is what wakes the chip from light sleep.
        for (gpio_num_t p : HOLD_PINS) gpio_sleep_sel_dis(p);
        for (const WakePin& w : WAKE_PINS) {
            gpio_wakeup_enable(w.pin, w.level);
            gpio_intr_enable(w.pin);
        }
    } else {
        for (const WakePin& w : WAKE_PINS) gpio_intr_disable(w.pin);
    }
}

uint32_t take_wake_flags() { return s_flags.exchange(0); }

} // namespace power

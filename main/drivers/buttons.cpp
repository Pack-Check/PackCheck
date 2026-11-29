/* =========================================================
 * Module  : buttons (driver)
 * Purpose : Debounced button events. See buttons.h.
 * ========================================================= */
#include "drivers/buttons.h"
#include "board/board_pins.h"
#include "core/clock.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char* TAG = "buttons";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t DEBOUNCE_MS   = 30;
constexpr uint32_t LONG_PRESS_MS = 2000;   // same as v1 calibration hold
constexpr UBaseType_t QUEUE_LEN  = 16;

constexpr int COUNT = static_cast<int>(buttons::Id::Count);

// Order must match buttons::Id
constexpr gpio_num_t PIN[COUNT] = {
    pins::BTN_ACCEPT,
    pins::BTN_DISPLAY_WAKE,
    pins::BTN_WIFI_SETUP,
    pins::BTN_CALIBRATION,
    pins::BTN_CALIBRATION_PG,
};

// ---------------------------------------------------------
// SECTION: Per-button state
// ---------------------------------------------------------
struct State {
    bool     stable_down;     // debounced level
    bool     raw_down;        // last raw sample
    uint32_t raw_since_ms;    // when raw level last changed
    uint32_t press_start_ms;  // when stable_down became true
    bool     long_fired;      // LongPress already sent for this press
};

State         s_state[COUNT] = {};
QueueHandle_t s_queue = nullptr;

bool read_down(int i)
{
    return gpio_get_level(PIN[i]) == 0;   // active LOW
}

void post(int i, buttons::Type type, uint32_t held_ms)
{
    buttons::Event ev{ static_cast<buttons::Id>(i), type, held_ms };
    if (xQueueSend(s_queue, &ev, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Event queue full, dropped %s %s",
                 buttons::name(ev.id), buttons::name(type));
    }
}

} // namespace

namespace buttons {

// ---------------------------------------------------------
// SECTION: Init
// ---------------------------------------------------------
bool init()
{
    uint64_t mask = 0;
    for (int i = 0; i < COUNT; ++i) {
        mask |= (1ULL << PIN[i]);
    }

    gpio_config_t cfg = {};
    cfg.pin_bit_mask = mask;
    cfg.mode         = GPIO_MODE_INPUT;
    cfg.pull_up_en   = GPIO_PULLUP_ENABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type    = GPIO_INTR_DISABLE;

    if (gpio_config(&cfg) != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config failed");
        return false;
    }

    s_queue = xQueueCreate(QUEUE_LEN, sizeof(Event));
    if (!s_queue) {
        ESP_LOGE(TAG, "Queue create failed");
        return false;
    }

    // A button already held at boot is treated as down, but will
    // not produce a LongPress (avoids surprise actions at power-on).
    uint32_t now = clock_ms::now();
    for (int i = 0; i < COUNT; ++i) {
        bool down = read_down(i);
        s_state[i] = { down, down, now, now, down };
        if (down) {
            ESP_LOGW(TAG, "%s held at boot (ignored until released)",
                     name(static_cast<Id>(i)));
        }
    }

    ESP_LOGI(TAG, "Ready (%d buttons, debounce %lu ms, long press %lu ms)",
             COUNT, (unsigned long)DEBOUNCE_MS, (unsigned long)LONG_PRESS_MS);
    return true;
}

// ---------------------------------------------------------
// SECTION: Sampling + debounce + event generation
// ---------------------------------------------------------
void update()
{
    uint32_t now = clock_ms::now();

    for (int i = 0; i < COUNT; ++i) {
        State& st = s_state[i];
        bool raw = read_down(i);

        if (raw != st.raw_down) {          // level changed: restart debounce
            st.raw_down = raw;
            st.raw_since_ms = now;
        }

        // Accept the new level only after it has been stable.
        if (st.raw_down != st.stable_down &&
            (now - st.raw_since_ms) >= DEBOUNCE_MS) {

            st.stable_down = st.raw_down;

            if (st.stable_down) {
                st.press_start_ms = now;
                st.long_fired = false;
                post(i, Type::Pressed, 0);
            } else {
                uint32_t held = now - st.press_start_ms;
                post(i, Type::Released, held);
                if (!st.long_fired) {
                    post(i, Type::Click, held);
                }
            }
        }

        // Long press fires once, while still held.
        if (st.stable_down && !st.long_fired &&
            (now - st.press_start_ms) >= LONG_PRESS_MS) {
            st.long_fired = true;
            post(i, Type::LongPress, now - st.press_start_ms);
        }
    }
}

bool next_event(Event& out)
{
    return s_queue && xQueueReceive(s_queue, &out, 0) == pdTRUE;
}

bool is_held(Id id)
{
    int i = static_cast<int>(id);
    return i >= 0 && i < COUNT && s_state[i].stable_down;
}

bool raw_down(Id id)
{
    int i = static_cast<int>(id);
    return i >= 0 && i < COUNT && read_down(i);
}

// ---------------------------------------------------------
// SECTION: Names for logs
// ---------------------------------------------------------
const char* name(Id id)
{
    switch (id) {
        case Id::Accept:          return "ACCEPT";
        case Id::DisplayWake:     return "DISPLAY_WAKE";
        case Id::WifiSetup:       return "WIFI_SETUP";
        case Id::Calibration:     return "CALIBRATION";
        case Id::CalibrationPage: return "CALIBRATION_PAGE";
        default:                  return "?";
    }
}

const char* name(Type type)
{
    switch (type) {
        case Type::Pressed:   return "PRESSED";
        case Type::Released:  return "RELEASED";
        case Type::Click:     return "CLICK";
        case Type::LongPress: return "LONG_PRESS";
        default:              return "?";
    }
}

} // namespace buttons

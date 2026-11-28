/* =========================================================
 * Module  : app_task
 * Purpose : 10 ms main loop. See app_task.h.
 * ========================================================= */
#include "core/app_task.h"
#include "drivers/buttons.h"
#include "drivers/buzzer.h"
#include "drivers/i2c_bus.h"
#include "services/motion.h"
#include "core/clock.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_task_wdt.h"

static const char* TAG = "app";

namespace {

constexpr uint32_t    TICK_MS     = 10;
constexpr uint32_t    STACK_BYTES = 6144;   // float logging needs headroom
constexpr UBaseType_t PRIORITY    = 5;    // above heartbeat, below Wi-Fi internals
constexpr BaseType_t  CORE        = 1;    // core 0 is left for networking

// ---------------------------------------------------------
// SECTION: TEST MAPPING (temporary, Steps 2-3)
// Lets you check every button and every buzzer pattern.
// Replaced by the real task/page logic in Step 4.
//   ACCEPT            click      -> start/stop task alert
//   DISPLAY_WAKE      click      -> confirm beep
//                     long press -> DIAG: buzzer pin held HIGH until release
//   WIFI_SETUP        click      -> error beep
//   CALIBRATION       click      -> motion debug log ON/OFF (5x per second)
//   CALIBRATION_PAGE  long press -> confirm beep (hold 2 s)
//                     click      -> error beep  (too short)
// ---------------------------------------------------------
void handle_button(const buttons::Event& ev)
{
    if (ev.type == buttons::Type::Released) {
        ESP_LOGI(TAG, "%s RELEASED after %lu ms",
                 buttons::name(ev.id), (unsigned long)ev.held_ms);
        // DIAG: end the forced-on buzzer test
        if (ev.id == buttons::Id::DisplayWake && ev.held_ms >= 2000) {
            buzzer::force(false);
        }
        return;
    }
    ESP_LOGI(TAG, "%s %s", buttons::name(ev.id), buttons::name(ev.type));

    using buttons::Id;
    using buttons::Type;
    using buzzer::Pattern;

    switch (ev.id) {
        case Id::Accept:
            if (ev.type == Type::Click) {
                if (buzzer::current() == Pattern::TaskAlert) {
                    buzzer::stop();
                    ESP_LOGI(TAG, "Test: task alert STOPPED");
                } else {
                    buzzer::play(Pattern::TaskAlert);
                    ESP_LOGI(TAG, "Test: task alert STARTED (click ACCEPT again to stop)");
                }
            }
            break;

        case Id::DisplayWake:
            if (ev.type == Type::Click)     buzzer::play(Pattern::Confirm);
            if (ev.type == Type::LongPress) buzzer::force(true);
            break;

        case Id::Calibration:
            if (ev.type == Type::Click) {
                motion::set_verbose(!motion::verbose());
                ESP_LOGI(TAG, "Motion debug log %s", motion::verbose() ? "ON" : "OFF");
            }
            break;

        case Id::WifiSetup:
            if (ev.type == Type::Click) buzzer::play(Pattern::Error);
            break;

        case Id::CalibrationPage:
            if (ev.type == Type::LongPress) buzzer::play(Pattern::Confirm);
            if (ev.type == Type::Click)     buzzer::play(Pattern::Error);
            break;

        default:
            break;
    }
}

// ---------------------------------------------------------
// SECTION: Main loop
// ---------------------------------------------------------
uint32_t s_move_start_ms = 0;

void app_loop(void*)
{
    esp_task_wdt_add(nullptr);
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        esp_task_wdt_reset();

        // 1. Drivers
        buttons::update();
        buzzer::update();

        // 2. Services
        switch (motion::update()) {
            case motion::Change::StartedMoving:
                s_move_start_ms = clock_ms::now();
                ESP_LOGI(TAG, ">>> CART MOVING");
                break;
            case motion::Change::Stopped:
                ESP_LOGI(TAG, ">>> CART STATIONARY (moved for %lu ms incl. 3 s stop delay)",
                         (unsigned long)(clock_ms::now() - s_move_start_ms));
                break;
            default:
                break;
        }

        // 3. Events
        buttons::Event ev;
        while (buttons::next_event(ev)) {
            handle_button(ev);
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TICK_MS));
    }
}

} // namespace

namespace app_task {

bool start()
{
    bool ok = true;
    ok &= buttons::init();
    ok &= buzzer::init();

    // I2C bus + sensors. Failures are logged; the cart keeps running.
    if (i2c_bus::init()) {
        i2c_bus::scan_and_log();
        ok &= motion::init();
    } else {
        ok = false;
    }
    if (!ok) {
        ESP_LOGE(TAG, "Some drivers failed to start (see errors above)");
        // Continue anyway: a broken button must not stop the cart.
    }

    if (xTaskCreatePinnedToCore(app_loop, "app", STACK_BYTES, nullptr,
                                PRIORITY, nullptr, CORE) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create app task");
        return false;
    }
    ESP_LOGI(TAG, "App task running (every %lu ms, core %d)",
             (unsigned long)TICK_MS, (int)CORE);
    return true;
}

} // namespace app_task

/* =========================================================
 * Module  : app_task
 * Purpose : 10 ms main loop. See app_task.h.
 * ========================================================= */
#include "core/app_task.h"
#include "drivers/buttons.h"
#include "drivers/buzzer.h"
#include "drivers/i2c_bus.h"
#include "services/motion.h"
#include "services/battery.h"
#include "services/tof.h"
#include "services/calibration.h"
#include "services/occupancy.h"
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
// SECTION: Calibration mode (technician, same flow as v1)
//   CALIBRATION_PAGE hold 2 s -> calibration mode ON (live readout)
//   CALIBRATION click         -> run calibration (mode must be ON)
//   CALIBRATION_PAGE click    -> calibration mode OFF
// ---------------------------------------------------------
bool     s_cal_mode = false;
uint32_t s_cal_last_print = 0;
constexpr uint32_t CAL_PRINT_MS = 500;

void print_cal_readout()
{
    // Read the sensors directly (works before calibration exists).
    tof::Reading f = tof::get(tof::Id::Tof1);
    tof::Reading n = tof::get(tof::Id::Tof2);
    calibration::Data c = calibration::get();
    occupancy::Debug d = occupancy::debug();

    auto now_mm = [](const tof::Reading& r) {
        return !r.ok ? -9 : (r.no_target ? -2 : r.mm);   // -9 down, -2 no target
    };
    if (calibration::running()) {
        ESP_LOGI(TAG, "[CAL] calibrating %d%% | far raw %4d | near raw %4d",
                 calibration::progress_percent(), f.raw_mm, n.raw_mm);
        return;
    }
    ESP_LOGI(TAG, "[CAL] far %4d (empty %4d, diff %4d) | near %4d (empty %4d, diff %4d) | %s",
             now_mm(f), c.valid ? c.tof1_mm : 0, d.far_diff,
             now_mm(n), c.valid ? c.tof2_mm : 0, d.near_diff,
             occupancy::name(occupancy::state()));
}

// ---------------------------------------------------------
// SECTION: TEST MAPPING (temporary, until the task logic step)
//   ACCEPT            click      -> start/stop task alert
//   DISPLAY_WAKE      click      -> confirm beep
//                     long press -> DIAG: buzzer pin held HIGH until release
//   WIFI_SETUP        click      -> error beep
//                     long press -> fuel gauge quick-start
//   CALIBRATION / CALIBRATION_PAGE -> calibration mode (see above)
// ---------------------------------------------------------
void handle_button(const buttons::Event& ev)
{
    if (ev.type == buttons::Type::Released) {
        if (ev.id == buttons::Id::DisplayWake && ev.held_ms >= 2000) {
            buzzer::force(false);   // end DIAG
        }
        return;
    }
    if (ev.type == buttons::Type::Pressed) return;   // act on Click / LongPress only
    ESP_LOGI(TAG, "%s %s", buttons::name(ev.id), buttons::name(ev.type));

    using buttons::Id;
    using buttons::Type;
    using buzzer::Pattern;

    switch (ev.id) {
        case Id::Accept:
            if (ev.type == Type::Click) {
                if (buzzer::current() == Pattern::TaskAlert) buzzer::stop();
                else                                         buzzer::play(Pattern::TaskAlert);
            }
            break;

        case Id::DisplayWake:
            if (ev.type == Type::Click)     buzzer::play(Pattern::Confirm);
            if (ev.type == Type::LongPress) buzzer::force(true);
            break;

        case Id::WifiSetup:
            if (ev.type == Type::Click)     buzzer::play(Pattern::Error);
            if (ev.type == Type::LongPress) battery::quick_start();
            break;

        case Id::CalibrationPage:
            if (ev.type == Type::LongPress && !s_cal_mode) {
                s_cal_mode = true;
                buzzer::play(Pattern::Confirm);
                ESP_LOGI(TAG, "CALIBRATION MODE ON (click CALIBRATION to calibrate, "
                              "click CALIBRATION_PAGE to exit)");
            } else if (ev.type == Type::Click && s_cal_mode) {
                s_cal_mode = false;
                ESP_LOGI(TAG, "CALIBRATION MODE OFF");
            }
            break;

        case Id::Calibration:
            if (ev.type != Type::Click) break;
            if (!s_cal_mode) {
                ESP_LOGW(TAG, "Ignored: hold CALIBRATION_PAGE 2 s first");
                buzzer::play(Pattern::Error);
            } else if (!calibration::start()) {
                ESP_LOGW(TAG, "Calibration already running");
            }
            break;

        default:
            break;
    }
}

// ---------------------------------------------------------
// SECTION: Main loop
// ---------------------------------------------------------
uint32_t s_move_start_ms = 0;
uint32_t s_loop_start = 0;
bool     s_tilt_checked = false;

void app_loop(void*)
{
    esp_task_wdt_add(nullptr);
    s_loop_start = clock_ms::now();
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        esp_task_wdt_reset();

        // 1. Drivers
        buttons::update();
        buzzer::update();

        // 2. Services
        battery::update();
        tof::update();

        switch (calibration::update()) {
            case calibration::Result::Done:
                occupancy::reset();
                buzzer::play(buzzer::Pattern::Confirm);
                break;
            case calibration::Result::Failed:
                buzzer::play(buzzer::Pattern::Error);
                break;
            default:
                break;
        }

        switch (occupancy::update()) {
            case occupancy::Change::Loaded:   ESP_LOGI(TAG, ">>> BAGS LOADED");   break;
            case occupancy::Change::Unloaded: ESP_LOGI(TAG, ">>> BAGS UNLOADED"); break;
            default: break;
        }

        // One-time mounting check once motion has settled (3 s after start)
        if (!s_tilt_checked && clock_ms::elapsed(s_loop_start, 3000)) {
            s_tilt_checked = true;
            if (calibration::is_valid() && !calibration::check_tilt()) occupancy::reset();
        }

        if (s_cal_mode && clock_ms::elapsed(s_cal_last_print, CAL_PRINT_MS)) {
            s_cal_last_print = clock_ms::now();
            print_cal_readout();
        }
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
        ok &= battery::init();
        ok &= tof::init();
        calibration::init();
        occupancy::init();
        ESP_LOGI(TAG, "I2C devices after TOF setup (expect 0x29 and 0x30 too):");
        i2c_bus::scan_and_log();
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

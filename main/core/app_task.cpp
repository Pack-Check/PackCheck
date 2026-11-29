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
#include "ui/ui.h"
#include "app/task.h"
#include "net/wifi.h"
#include "core/clock.h"

#include <cstring>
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
// SECTION: Cart health and "which page now"
//   Priority: Wi-Fi setup (technician asked) > sensor fault >
//             calibration needed > task > home.
//   Faults show even in the middle of a task; the task is kept
//   (paused) and its page comes back once the fault is fixed.
// ---------------------------------------------------------
bool s_sensor_fault = false;
bool s_position_changed = false;

bool cart_ready()
{
    return calibration::is_valid() && !s_sensor_fault && !s_cal_mode;
}

ui::TaskInfo to_ui(const task::Info& t)
{
    ui::TaskInfo u = {};
    u.floor = t.floor;
    memcpy(u.room, t.room, sizeof u.room);
    memcpy(u.type, t.type, sizeof u.type);
    return u;
}

void show_task_page()
{
    switch (task::state()) {
        case task::State::WaitingForAccept:
            ui::show_request(to_ui(task::info()));
            break;
        case task::State::Waiting:
        case task::State::InProgress:
            ui::show_task(to_ui(task::info()));
            break;
        case task::State::CartReachedGuest:
            if (task::in_window()) {
                ui::show_completed();
            } else {
                ui::show_task(to_ui(task::info()));
                ui::set_task_stage(1);
            }
            break;
        default:
            ui::show_home();
            break;
    }
}

void show_rest_page()
{
    bool fault = s_sensor_fault || !calibration::is_valid();
    if (fault && task::state() == task::State::WaitingForAccept) buzzer::stop();

    if (wifi::status() == wifi::Status::Setup)
        ui::show_wifi_setup(wifi::setup_ap_name(), wifi::setup_ap_password());
    else if (s_sensor_fault)           ui::show_sensor_fault("Distance sensors not responding");
    else if (!calibration::is_valid()) ui::show_needs_calibration(s_position_changed);
    else if (task::active())           show_task_page();
    else                               ui::show_home();
}

// ---------------------------------------------------------
// SECTION: Tasks (glue between task logic, screen and buzzer)
// ---------------------------------------------------------

// Entry point for a new request. The MQTT step will call this
// (through a queue) when the server assigns a job to this cart.
task::AssignResult request_received(const task::Info& info)
{
    task::AssignResult r = task::assign(info, cart_ready());
    if (r == task::AssignResult::Ok) {
        ui::show_request(to_ui(info));
        buzzer::play(buzzer::Pattern::TaskAlert);
    }
    return r;
}

void handle_task_event(task::Event e)
{
    switch (e) {
        case task::Event::AlertTimeout:
            buzzer::stop();
            break;
        case task::Event::Started:
            ESP_LOGI(TAG, ">>> TASK: cart on the way");
            break;
        case task::Event::Loaded:
            ESP_LOGI(TAG, ">>> TASK: bags picked up, deliver them");
            ui::set_task_stage(1);
            break;
        case task::Event::Unloading:        // bags off: tick page, ACCEPT or 5 s
            buzzer::play(buzzer::Pattern::Confirm);
            ui::show_completed();
            break;
        case task::Event::UnloadCancelled:  // bags back: return to the task
            ui::show_task(to_ui(task::info()));
            ui::set_task_stage(1);
            break;
        case task::Event::Completed:
            ESP_LOGI(TAG, ">>> TASK COMPLETED (automatically, no ACCEPT)");
            break;
        case task::Event::Finished:
            show_rest_page();               // home; screen off after 30 s
            break;
        default:
            break;
    }
}

// ACCEPT is the only button a bellboy uses (same as v1).
//   request page   : accept
//   completed page : complete the task now (else auto after 5 s)
//   anything else  : wake the screen, show the task again (60 s)
//   Long press does nothing (an accidental hold must never
//   complete a task). While the cart has a fault: wake only.
void handle_accept(buttons::Type type)
{
    if (type != buttons::Type::Click) return;

    if (!cart_ready()) {
        ui::wake();
        return;
    }
    if (task::accept()) {
        buzzer::stop();
        buzzer::play(buzzer::Pattern::Confirm);
        ui::show_task(to_ui(task::info()));
    } else if (task::confirm_delivery()) {
        ESP_LOGI(TAG, ">>> TASK COMPLETED (ACCEPT)");
        buzzer::play(buzzer::Pattern::Confirm);
    } else {
        ui::wake();
    }
}

// ---------------------------------------------------------
// SECTION: Wi-Fi setup (same as v1: only at power-on)
//   Hold WIFI_SETUP while powering on, keep holding until the
//   confirm beep (BOOT_SETUP_HOLD_MS). During setup, holding
//   WIFI_SETUP 2 s cancels it. While running, WIFI_SETUP can never
//   start setup: an accidental press must not take the cart off
//   the network.
// ---------------------------------------------------------
constexpr uint32_t BOOT_SETUP_HOLD_MS = 2000;
bool s_ignore_wifi_btn = false;    // still held from the boot check

bool boot_setup_requested()
{
    if (!buttons::raw_down(buttons::Id::WifiSetup)) return false;
    ESP_LOGI(TAG, "WIFI_SETUP held at power-on: keep holding for Wi-Fi setup...");
    uint32_t t0 = clock_ms::now();
    while (!clock_ms::elapsed(t0, BOOT_SETUP_HOLD_MS)) {
        if (!buttons::raw_down(buttons::Id::WifiSetup)) {
            ESP_LOGI(TAG, "Released too early: normal start");
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}

void handle_wifi_setup_button()
{
    if (wifi::status() == wifi::Status::Setup) {
        ESP_LOGI(TAG, "Wi-Fi setup cancelled");
        wifi::cancel_setup();
        buzzer::play(buzzer::Pattern::Confirm);
    } else {
        ESP_LOGI(TAG, "Wi-Fi setup: hold WIFI_SETUP while powering on");
    }
}

void monitor_wifi()
{
    static wifi::Status last = wifi::Status::Connecting;
    static bool first = true;
    static bool last_pw = false;
    wifi::Status st = wifi::status();
    bool pw = wifi::password_rejected();
    if (!first && st == last && pw == last_pw) return;
    last_pw = pw;

    ui::set_wifi(st == wifi::Status::Connected     ? ui::WifiView::Connected
               : st == wifi::Status::NoCredentials ? ui::WifiView::NotSetUp
               : pw                                ? ui::WifiView::WrongPassword
                                                   : ui::WifiView::Connecting);
    bool page_change = st == wifi::Status::Setup || (!first && last == wifi::Status::Setup);
    if (page_change && !s_cal_mode) show_rest_page();
    last = st;
    first = false;
}

// ---------------------------------------------------------
// SECTION: TEST (temporary, until MQTT delivers real requests)
//   WIFI_SETUP click      -> fake request (alternates check-out /
//                            check-in)
//   DISPLAY_WAKE long     -> DIAG: buzzer pin held HIGH until release
// ---------------------------------------------------------
void fake_request()
{
    static int n = 0;
    const task::Info list[] = {
        { 4, "412", "Check-out" },
        { 2, "215", "Check-in"  },
    };
    task::AssignResult r = request_received(list[n++ % 2]);
    ESP_LOGI(TAG, "TEST: fake request -> %s", task::name(r));
    if (r != task::AssignResult::Ok) buzzer::play(buzzer::Pattern::Error);
}

void handle_button(const buttons::Event& ev)
{
    // The boot-check hold continues into the loop: ignore it until
    // the technician lets go, so it can't cancel the setup it started.
    if (s_ignore_wifi_btn && ev.id == buttons::Id::WifiSetup) {
        if (ev.type == buttons::Type::Released) s_ignore_wifi_btn = false;
        return;
    }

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
            handle_accept(ev.type);
            break;

        case Id::DisplayWake:
            if (ev.type == Type::Click)     ui::wake();
            if (ev.type == Type::LongPress) buzzer::force(true);
            break;

        case Id::WifiSetup:
            if (ev.type == Type::Click)     fake_request();
            if (ev.type == Type::LongPress) handle_wifi_setup_button();
            break;

        case Id::CalibrationPage:
            if (ev.type == Type::LongPress && !s_cal_mode) {
                if (task::active()) {
                    ESP_LOGW(TAG, "Task %s is paused while calibrating. The cart must be "
                                  "EMPTY to calibrate: put the bags back before closing "
                                  "the calibration page.", task::name(task::state()));
                }
                s_cal_mode = true;
                buzzer::play(Pattern::Confirm);
                ui::show_calibration();
                ESP_LOGI(TAG, "CALIBRATION MODE ON (click CALIBRATION to calibrate, "
                              "click CALIBRATION_PAGE to exit)");
            } else if (ev.type == Type::Click && s_cal_mode) {
                if (calibration::running()) {
                    ESP_LOGW(TAG, "Wait for calibration to finish");
                    break;
                }
                s_cal_mode = false;
                ESP_LOGI(TAG, "CALIBRATION MODE OFF");
                show_rest_page();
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
// SECTION: Running tilt check (sensor mounting moved?)
//   Judged only when gravity is clean:
//     - calibrated, not in calibration mode
//     - cart STATIONARY for TILT_SETTLE_MS
//   Also during a task: a moved sensor makes bag detection wrong,
//   so the warning shows and the task pauses until recalibrated.
//   Tilt must stay beyond the limit for TILT_HOLD_MS (ramps, a
//   bump while parking) before calibration is invalidated.
//   Total after a real change: ~3 s stop delay + 5 s + 10 s.
// ---------------------------------------------------------
constexpr uint32_t TILT_CHECK_EVERY_MS = 500;
constexpr uint32_t TILT_SETTLE_MS      = 5000;
constexpr uint32_t TILT_HOLD_MS        = 10000;

uint32_t s_still_since    = 0;
uint32_t s_tilt_bad_since = 0;     // 0 = tilt currently OK
uint32_t s_tilt_last      = 0;

void monitor_tilt()
{
    uint32_t now = clock_ms::now();
    if (!clock_ms::elapsed(s_tilt_last, TILT_CHECK_EVERY_MS)) return;
    s_tilt_last = now;

    bool still = motion::state() == motion::State::Stationary;

    if (!still) s_still_since = now;
    if (!calibration::is_valid() || s_cal_mode || calibration::running() ||
        !still || (now - s_still_since) < TILT_SETTLE_MS) {
        s_tilt_bad_since = 0;
        return;
    }

    float dp = 0, dr = 0;
    if (calibration::tilt_ok(&dp, &dr)) {
        if (s_tilt_bad_since) ESP_LOGI(TAG, "Tilt back within limit");
        s_tilt_bad_since = 0;
        return;
    }
    if (!s_tilt_bad_since) {
        s_tilt_bad_since = now;
        ESP_LOGW(TAG, "Tilt beyond limit (pitch diff %.1f, roll diff %.1f), confirming for %lu s",
                 dp, dr, (unsigned long)(TILT_HOLD_MS / 1000));
        return;
    }
    if ((now - s_tilt_bad_since) >= TILT_HOLD_MS) {
        s_tilt_bad_since = 0;
        calibration::invalidate_for_tilt();
        occupancy::reset();
        s_position_changed = true;
        buzzer::play(buzzer::Pattern::Error);
        show_rest_page();
    }
}

// ---------------------------------------------------------
// SECTION: Running sensor check
//   Both distance sensors down for SENSOR_FAULT_MS -> fault page
//   (also mid-task). The tof service keeps retrying them; when one
//   works again the fault clears and the previous page returns.
//   One sensor down: occupancy continues with the other one.
// ---------------------------------------------------------
constexpr uint32_t SENSOR_FAULT_MS = 3000;
uint32_t s_both_down_since = 0;

void monitor_sensors()
{
    bool down = !tof::get(tof::Id::Tof1).ok && !tof::get(tof::Id::Tof2).ok;
    uint32_t now = clock_ms::now();

    if (!down) {
        s_both_down_since = 0;
        if (s_sensor_fault) {
            s_sensor_fault = false;
            ESP_LOGI(TAG, "Distance sensors working again");
            occupancy::reset();
            if (!s_cal_mode) show_rest_page();
        }
        return;
    }
    if (!s_both_down_since) s_both_down_since = now;
    if (!s_sensor_fault && (now - s_both_down_since) >= SENSOR_FAULT_MS) {
        s_sensor_fault = true;
        ESP_LOGE(TAG, "SENSOR FAULT: both distance sensors down");
        buzzer::play(buzzer::Pattern::Error);
        if (!s_cal_mode) show_rest_page();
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
                s_position_changed = false;
                ui::set_calibration_result(true, "");
                buzzer::play(buzzer::Pattern::Confirm);
                break;
            case calibration::Result::Failed:
                ui::set_calibration_result(false, calibration::last_error());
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

        monitor_sensors();
        monitor_wifi();
        task::set_paused(!cart_ready());
        handle_task_event(task::update(occupancy::state(), motion::state()));

        // One-time mounting check once motion has settled (3 s after start)
        if (!s_tilt_checked && clock_ms::elapsed(s_loop_start, 3000)) {
            s_tilt_checked = true;
            if (calibration::is_valid() && !calibration::check_tilt()) {
                occupancy::reset();
                s_position_changed = true;
                if (!s_cal_mode) show_rest_page();
            }
        }

        if (s_tilt_checked) monitor_tilt();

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

        // 4. Screen (drawing itself happens in the UI task)
        ui::update();

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TICK_MS));
    }
}

} // namespace

namespace app_task {

bool start()
{
    bool ok = true;
    ok &= ui::init();               // first: logo on screen while the rest starts
    ok &= buttons::init();
    ok &= buzzer::init();

    if (boot_setup_requested()) {
        ESP_LOGI(TAG, "Wi-Fi SETUP requested at power-on (release the button)");
        wifi::request_setup();          // the net task starts the hotspot
        buzzer::play(buzzer::Pattern::Confirm);
        s_ignore_wifi_btn = true;
    }

    // I2C bus + sensors. Failures are logged; the cart keeps running.
    if (i2c_bus::init()) {
        i2c_bus::scan_and_log();
        ok &= motion::init();
        ok &= battery::init();
        if (!tof::init()) {
            ok = false;
            s_sensor_fault = true;
        }
        calibration::init();
        occupancy::init();
        task::init();
        ESP_LOGI(TAG, "I2C devices after TOF setup (expect 0x29 and 0x30 too):");
        i2c_bus::scan_and_log();
    } else {
        ok = false;
        s_sensor_fault = true;
    }
    show_rest_page();               // shown once the logo time is over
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

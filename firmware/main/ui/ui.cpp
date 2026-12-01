/* =========================================================
 * Module  : ui
 * Purpose : See ui.h.
 * ========================================================= */
#include "ui/ui.h"
#include "ui/gfx.h"
#include "ui/screens.h"
#include "drivers/ili9341.h"
#include "services/battery.h"
#include "services/occupancy.h"
#include "services/tof.h"
#include "services/calibration.h"
#include "core/clock.h"

#include <cstdio>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_app_desc.h"
#include "esp_timer.h"
#include "esp_log.h"

static const char* TAG = "ui";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t HOME_OFF_MS      = 30000;
constexpr uint32_t TASK_OFF_MS      = 60000;   // after ACCEPT / ACCEPT wake
constexpr uint32_t UPDATE_OFF_MS    = 15000;   // updating page: on 15 s when woken
constexpr uint32_t BOOT_MIN_MS      = 2000;    // logo visible at least this long
constexpr uint32_t LIVE_REFRESH_MS  = 250;     // live values (calibration page)
constexpr uint32_t STATUS_REFRESH_MS= 1000;    // battery / cart status

constexpr uint32_t    TASK_STACK = 6144;
constexpr UBaseType_t TASK_PRIO  = 3;          // below the app task (5)
constexpr BaseType_t  TASK_CORE  = 1;

// ---------------------------------------------------------
// SECTION: Shared with the UI task (guarded by s_lock)
// ---------------------------------------------------------
SemaphoreHandle_t s_lock = nullptr;
TaskHandle_t      s_task = nullptr;
ui::Model         s_shared = {};
bool              s_shared_on = true;

// ---------------------------------------------------------
// SECTION: App-task side state
// ---------------------------------------------------------
ui::Model s_m = {};             // working copy
bool      s_on = true;          // screen wanted on
uint32_t  s_page_since = 0;     // when the page was entered
uint32_t  s_activity = 0;       // off-timer start
uint32_t  s_last_live = 0;
bool      s_have_pending = false;
ui::Page  s_pending = ui::Page::Home;

void publish()
{
    if (!s_lock) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    memcpy(&s_shared, &s_m, sizeof s_m);   // memcpy: padding too, so memcmp works
    s_shared_on = s_on;
    xSemaphoreGive(s_lock);
    xTaskNotifyGive(s_task);
}

void power(bool on)
{
    if (on == s_on) return;
    s_on = on;
    s_activity = clock_ms::now();
    ESP_LOGI(TAG, "Screen %s (page %s)", on ? "ON" : "OFF", ui::name(s_m.page));
}

bool s_quiet_next = false;        // next page change must not switch the screen on

void enter(ui::Page p, bool power_on = true)
{
    if (s_quiet_next) { power_on = false; s_quiet_next = false; }
    // During boot the logo stays up for BOOT_MIN_MS; remember the page.
    if (s_m.page == ui::Page::Boot && !clock_ms::elapsed(s_page_since, BOOT_MIN_MS)) {
        s_pending = p;
        s_have_pending = true;
        return;
    }
    if (p != s_m.page) ESP_LOGI(TAG, "Page %s -> %s", ui::name(s_m.page), ui::name(p));
    s_m.page = p;
    s_page_since = s_activity = clock_ms::now();
    if (power_on) power(true);
    s_last_live = 0;              // refresh data right away
}

// Copy current sensor/battery values into the model.
void collect()
{
    float v = battery::volts();
    s_m.battery_pct = v > 0 ? battery::percent() : -1;
    battery::Level lv = battery::level();
    s_m.battery_low = lv == battery::Level::Low || lv == battery::Level::Critical;

    switch (occupancy::state()) {
        case occupancy::State::Empty:         s_m.occ = ui::Occ::Empty;         break;
        case occupancy::State::Occupied:      s_m.occ = ui::Occ::Loaded;        break;
        case occupancy::State::NotCalibrated: s_m.occ = ui::Occ::NotCalibrated; break;
        default:                              s_m.occ = ui::Occ::Unknown;       break;
    }

    if (s_m.page == ui::Page::Calibration) {
        calibration::Data c = calibration::get();
        for (int i = 0; i < 2; i++) {
            tof::Reading r = tof::get(i == 0 ? tof::Id::Tof1 : tof::Id::Tof2);
            s_m.sensor[i] = !r.ok        ? ui::SensorView::Down
                          : r.no_target  ? ui::SensorView::NoTarget
                          : r.mm < 0     ? ui::SensorView::Waiting
                                         : ui::SensorView::Ok;
            s_m.mm[i] = r.mm;
        }
        s_m.base_mm[0]   = c.tof1_mm;
        s_m.base_mm[1]   = c.tof2_mm;
        s_m.cal_valid    = c.valid;
        s_m.cal_running  = calibration::running();
        s_m.cal_progress = calibration::progress_percent();
    }
}

// ---------------------------------------------------------
// SECTION: Load measurement (diagnostics)
//   Every frame: draw time (CPU builds the page in memory) and send
//   time (SPI DMA moves changed pixels; the CPU mostly waits, free
//   for other tasks). One line per page change, and a summary every
//   LOAD_REPORT_MS while frames are being drawn.
// ---------------------------------------------------------
constexpr uint32_t LOAD_REPORT_MS = 30000;

struct Load {
    int     frames;
    int64_t draw_us, send_us, draw_max, send_max;
    int64_t since;
};
Load s_load = {};

void load_frame(ui::Page page, ui::Page prev, int64_t draw_us, int64_t send_us)
{
    s_load.frames++;
    s_load.draw_us += draw_us;
    s_load.send_us += send_us;
    if (draw_us > s_load.draw_max) s_load.draw_max = draw_us;
    if (send_us > s_load.send_max) s_load.send_max = send_us;
    if (page != prev) {
        ESP_LOGI(TAG, "Frame %s: draw %.1f ms, send %.1f ms (%d KB changed)",
                 ui::name(page), draw_us / 1000.0, send_us / 1000.0,
                 gfx::last_flush_bytes() / 1024);
    }
}

void load_report()
{
    int64_t now = esp_timer_get_time();
    if (s_load.since == 0) s_load.since = now;
    int64_t span = now - s_load.since;
    if (span < (int64_t)LOAD_REPORT_MS * 1000) return;
    if (s_load.frames) {
        ESP_LOGI(TAG, "LOAD last %lld s: %d frames | draw avg %.1f max %.1f ms | "
                      "send avg %.1f max %.1f ms | CPU for drawing %.2f%% of one core",
                 span / 1000000, s_load.frames,
                 s_load.draw_us / 1000.0 / s_load.frames, s_load.draw_max / 1000.0,
                 s_load.send_us / 1000.0 / s_load.frames, s_load.send_max / 1000.0,
                 100.0 * s_load.draw_us / span);
    }
    s_load = {};
    s_load.since = now;
}

// ---------------------------------------------------------
// SECTION: UI task (drawing + display power)
// ---------------------------------------------------------
void ui_task(void*)
{
    ui::Model last = {};
    bool drawn = false;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(500));

        ui::Model m;
        bool want_on;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        memcpy(&m, &s_shared, sizeof m);
        want_on = s_shared_on;
        xSemaphoreGive(s_lock);

        if (!want_on) {
            if (ili9341::is_powered()) ili9341::power_off();
            drawn = false;
            continue;
        }

        bool fresh = false;
        if (!ili9341::is_powered()) {
            if (!ili9341::power_on()) {
                vTaskDelay(pdMS_TO_TICKS(2000));    // retry later
                continue;
            }
            gfx::invalidate();
            fresh = true;
        }

        load_report();
        if (fresh || !drawn || memcmp(&m, &last, sizeof m) != 0) {
            int64_t t0 = esp_timer_get_time();
            screens::draw(m);
            int64_t t1 = esp_timer_get_time();
            if (!gfx::flush()) ESP_LOGW(TAG, "Display write failed");
            int64_t t2 = esp_timer_get_time();
            load_frame(m.page, drawn ? last.page : ui::Page::Boot, t1 - t0, t2 - t1);
            if (fresh && m.page == ui::Page::Boot) {
                ESP_LOGI(TAG, "Frame BOOT: draw %.1f ms, send %.1f ms (%d KB)",
                         (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, gfx::last_flush_bytes() / 1024);
            }
            memcpy(&last, &m, sizeof m);
            drawn = true;
            if (fresh) ili9341::display_on();       // first frame ready: light up
        }
    }
}

} // namespace

namespace ui {

// ---------------------------------------------------------
// SECTION: Start-up
// ---------------------------------------------------------
bool init()
{
    memset(&s_m, 0, sizeof s_m);
    s_m.page = Page::Boot;
    s_m.floor = -1;
    s_m.battery_pct = -1;
    snprintf(s_m.version, sizeof s_m.version, "v%s", esp_app_get_description()->version);
    s_page_since = s_activity = clock_ms::now();
    s_on = true;

    if (!ili9341::init() || !gfx::init()) return false;
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return false;
    memcpy(&s_shared, &s_m, sizeof s_m);
    if (xTaskCreatePinnedToCore(ui_task, "ui", TASK_STACK, nullptr,
                                TASK_PRIO, &s_task, TASK_CORE) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create UI task");
        return false;
    }
    publish();
    ESP_LOGI(TAG, "Ready (boot page)");
    return true;
}

// ---------------------------------------------------------
// SECTION: Periodic work (app task)
// ---------------------------------------------------------
void update()
{
    if (!s_task) return;
    uint32_t now = clock_ms::now();

    if (s_m.page == Page::Boot && s_have_pending && clock_ms::elapsed(s_page_since, BOOT_MIN_MS)) {
        s_have_pending = false;
        enter(s_pending);
    }

    // Screen power rules
    switch (s_m.page) {
        case Page::Home:
            if (s_on && clock_ms::elapsed(s_activity, HOME_OFF_MS)) power(false);
            break;
        case Page::Task:
            if (s_on && clock_ms::elapsed(s_activity, TASK_OFF_MS)) power(false);
            break;
        case Page::Updating:
            if (s_on && clock_ms::elapsed(s_activity, UPDATE_OFF_MS)) power(false);
            break;
        default:
            break;      // other pages stay on
    }

    // Live data (only while someone can see it)
    uint32_t every = s_m.page == Page::Calibration ? LIVE_REFRESH_MS : STATUS_REFRESH_MS;
    if (s_on && (s_last_live == 0 || (now - s_last_live) >= every)) {
        s_last_live = now;
        collect();
    }

    // Publish when anything changed (cheap compare, 200-byte struct)
    static Model sent = {};
    static bool  sent_on = false;
    if (memcmp(&sent, &s_m, sizeof s_m) != 0 || sent_on != s_on) {
        memcpy(&sent, &s_m, sizeof s_m);
        sent_on = s_on;
        publish();
    }
}

// ---------------------------------------------------------
// SECTION: Pages
// ---------------------------------------------------------
void show_home()        { enter(Page::Home); }
void show_completed()   { enter(Page::Completed); }

void show_request(const TaskInfo& t)
{
    s_m.task = t;
    enter(Page::Request);
}

void show_task(const TaskInfo& t)
{
    s_m.task = t;
    s_m.task_stage = 0;
    enter(Page::Task);
}

void show_calibration()
{
    s_m.cal_result = CalResult::None;
    s_m.cal_msg[0] = 0;
    enter(Page::Calibration);
}

void show_needs_calibration(bool position_changed)
{
    s_m.position_changed = position_changed;
    enter(Page::NeedsCalibration);
}

void show_sensor_fault(const char* what)
{
    snprintf(s_m.fault, sizeof s_m.fault, "%s", what);
    enter(Page::SensorFault);
}

Page page() { return s_have_pending ? s_pending : s_m.page; }

void wake()
{
    if (s_m.page == Page::Boot) return;
    s_activity = clock_ms::now();
    power(true);
}

bool screen_on() { return s_on; }
void quiet_next() { s_quiet_next = true; }

void set_floor(int floor)   { s_m.floor = floor; }
void set_task_stage(uint8_t s) { s_m.task_stage = s; }
void set_wifi(WifiView w)   { s_m.wifi = w; }
void set_mqtt(MqttView m)   { s_m.mqtt = m; }
void set_maintenance(bool on) { s_m.maintenance = on; }

void show_wifi_setup(const char* hotspot, const char* password)
{
    snprintf(s_m.setup_ap, sizeof s_m.setup_ap, "%s", hotspot);
    snprintf(s_m.setup_pass, sizeof s_m.setup_pass, "%s", password);
    enter(Page::WifiSetup);
}

void show_updating()
{
    if (s_m.page != Page::Updating) enter(Page::Updating, false);
}

void set_update_progress(int pct) { s_m.update_pct = pct; }

void set_calibration_result(bool ok, const char* message)
{
    s_m.cal_result = ok ? CalResult::Ok : CalResult::Failed;
    snprintf(s_m.cal_msg, sizeof s_m.cal_msg, "%s", message ? message : "");
    s_last_live = 0;
}

const char* name(Page p)
{
    switch (p) {
        case Page::Boot:             return "BOOT";
        case Page::Home:             return "HOME";
        case Page::Request:          return "REQUEST";
        case Page::Task:             return "TASK";
        case Page::Completed:        return "COMPLETED";
        case Page::Calibration:      return "CALIBRATION";
        case Page::NeedsCalibration: return "NEEDS_CALIBRATION";
        case Page::SensorFault:      return "SENSOR_FAULT";
        case Page::WifiSetup:        return "WIFI_SETUP";
        case Page::Updating:         return "UPDATING";
    }
    return "?";
}

} // namespace ui

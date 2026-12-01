/* =========================================================
 * Module  : tof (service)
 * Purpose : See tof.h.
 * ========================================================= */
#include "services/tof.h"
#include "drivers/vl53l0x.h"
#include "board/board_pins.h"
#include "core/clock.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "tof";

namespace {

// ---------------------------------------------------------
// SECTION: Settings (same as v1 Config.h)
// ---------------------------------------------------------
constexpr uint8_t  TOF1_ADDR        = 0x30;
constexpr uint8_t  TOF2_ADDR        = 0x29;
constexpr float    SIGNAL_LIMIT     = 0.1f;
constexpr uint8_t  VCSEL_PRE        = 18;
constexpr uint8_t  VCSEL_FINAL      = 14;
constexpr uint32_t BUDGET_US        = 66000;
constexpr int      MAX_VALID_MM     = 2000;
constexpr int      MEDIAN_WINDOW    = 5;
constexpr float    EMA_ALPHA        = 0.3f;
constexpr uint32_t NO_TARGET_MS     = 1000;   // invalid this long = nothing there

constexpr uint32_t RETRY_INIT_MS    = 15000;
constexpr int      MAX_IO_ERRORS    = 5;
constexpr uint32_t VERBOSE_EVERY_MS = 500;

constexpr int N = static_cast<int>(tof::Id::Count);

// ---------------------------------------------------------
// SECTION: Per-sensor state
// ---------------------------------------------------------
struct Filter {
    int   buf[MEDIAN_WINDOW] = {};
    int   count = 0, idx = 0;
    float ema = -1;
    int   last_good = -1;
};

struct Sensor {
    Vl53l0x    dev;
    gpio_num_t xshut = GPIO_NUM_14;
    uint8_t    addr = 0x29;
    const char* name = "";
    bool       ok = false;
    bool       announced = false;   // "ready" logged once
    int        io_errors = 0;
    int        raw = -1;
    uint32_t   last_valid_ms = 0;
    Filter     f;
};

Sensor s_sensor[N];

void setup_table()
{
    s_sensor[0].xshut = pins::TOF1_XSHUT; s_sensor[0].addr = TOF1_ADDR; s_sensor[0].name = "TOF1";
    s_sensor[1].xshut = pins::TOF2_XSHUT; s_sensor[1].addr = TOF2_ADDR; s_sensor[1].name = "TOF2";
}

bool     s_verbose = false;
bool     s_asleep = false;
uint32_t s_last_retry = 0;
uint32_t s_last_verbose = 0;

int median(const Filter& f)
{
    int t[MEDIAN_WINDOW];
    for (int i = 0; i < f.count; ++i) t[i] = f.buf[i];
    for (int i = 1; i < f.count; ++i) {          // insertion sort, n <= 5
        int v = t[i], j = i - 1;
        while (j >= 0 && t[j] > v) { t[j + 1] = t[j]; --j; }
        t[j + 1] = v;
    }
    return t[f.count / 2];
}

void reset_filter(Filter& f) { f = Filter{}; }

void push_sample(Sensor& s, int raw)
{
    s.raw = raw;
    if (raw <= 0 || raw >= MAX_VALID_MM) return;   // 8190/8191 = no target
    Filter& f = s.f;
    f.buf[f.idx] = raw;
    f.idx = (f.idx + 1) % MEDIAN_WINDOW;
    if (f.count < MEDIAN_WINDOW) f.count++;
    int med = median(f);
    f.ema = (f.ema < 0) ? med : f.ema + EMA_ALPHA * (med - f.ema);
    f.last_good = static_cast<int>(f.ema + 0.5f);
    s.last_valid_ms = clock_ms::now();
}

// Bring one sensor up at the default address, move it if needed,
// configure like v1 and start ranging.
bool bring_up(Sensor& s)
{
    gpio_set_level(s.xshut, 1);
    vTaskDelay(pdMS_TO_TICKS(20));                // boot time after XSHUT

    bool ok = s.dev.init(0x29);
    if (ok && s.addr != 0x29) ok = s.dev.set_address(s.addr);
    ok = ok && s.dev.set_signal_rate_limit(SIGNAL_LIMIT);
    ok = ok && s.dev.set_vcsel_pulse_period(Vl53l0x::VcselType::PreRange, VCSEL_PRE);
    ok = ok && s.dev.set_vcsel_pulse_period(Vl53l0x::VcselType::FinalRange, VCSEL_FINAL);
    ok = ok && s.dev.set_timing_budget_us(BUDGET_US);
    ok = ok && s.dev.start_continuous();

    if (!ok) {
        // Keep a failed sensor OFF so it can't sit on 0x29 and
        // collide with the other one.
        gpio_set_level(s.xshut, 0);
        ESP_LOGE(TAG, "%s failed to start", s.name);
    } else if (!s.announced) {            // first start only: idle checks wake them every 30 s
        s.announced = true;
        ESP_LOGI(TAG, "%s ready at 0x%02X (budget %lu us)",
                 s.name, s.addr, (unsigned long)s.dev.timing_budget_us());
    }
    s.ok = ok;
    s.io_errors = 0;
    s.raw = -1;
    reset_filter(s.f);
    return ok;
}

bool bring_up_all()
{
    // Both off, then one at a time (address assignment needs this order).
    for (auto& s : s_sensor) gpio_set_level(s.xshut, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    bool any = false;
    for (auto& s : s_sensor) any |= bring_up(s);
    s_last_retry = clock_ms::now();
    return any;
}

} // namespace

namespace tof {

bool init()
{
    setup_table();
    return bring_up_all();
}

// ---------------------------------------------------------
// SECTION: Update (non-blocking)
// ---------------------------------------------------------
void update()
{
    if (s_asleep) return;
    uint32_t now = clock_ms::now();

    // Retry if any sensor is down (re-inits both: required for addressing)
    bool any_down = !s_sensor[0].ok || !s_sensor[1].ok;
    if (any_down && (now - s_last_retry) >= RETRY_INIT_MS) {
        ESP_LOGW(TAG, "Retrying sensor init");
        bring_up_all();
    }

    for (auto& s : s_sensor) {
        if (!s.ok) continue;
        uint16_t mm = 0;
        if (s.dev.try_read(mm)) {
            s.io_errors = 0;
            push_sample(s, mm);
        } else if (s.dev.error()) {
            if (++s.io_errors >= MAX_IO_ERRORS) {
                s.ok = false;
                ESP_LOGE(TAG, "%s stopped responding", s.name);
            }
        }
    }

    if (s_verbose && (now - s_last_verbose) >= VERBOSE_EVERY_MS) {
        s_last_verbose = now;
        Reading a = get(Id::Tof1), b = get(Id::Tof2);
        ESP_LOGI(TAG, "TOF1 raw=%4d filt=%4d%s | TOF2 raw=%4d filt=%4d%s",
                 a.raw_mm, a.mm, !a.ok ? " DOWN" : (a.no_target ? " NO-TARGET" : ""),
                 b.raw_mm, b.mm, !b.ok ? " DOWN" : (b.no_target ? " NO-TARGET" : ""));
    }
}

Reading get(Id id)
{
    const Sensor& s = s_sensor[static_cast<int>(id)];
    uint32_t age = (s.last_valid_ms == 0) ? UINT32_MAX : clock_ms::now() - s.last_valid_ms;
    bool no_target = s.ok && age > NO_TARGET_MS;
    if (no_target && s.f.count > 0) {
        // Forget the stale value so it can't come back later.
        Sensor& m = s_sensor[static_cast<int>(id)];
        reset_filter(m.f);
    }
    return { s.f.last_good, s.raw, s.ok, no_target, age };
}

// ---------------------------------------------------------
// SECTION: Power
// ---------------------------------------------------------
bool sleep()
{
    for (auto& s : s_sensor) {
        if (s.ok) s.dev.stop_continuous();
        gpio_set_level(s.xshut, 0);
        s.ok = false;
    }
    s_asleep = true;
    ESP_LOGD(TAG, "Sensors off");
    return true;
}

bool wake()
{
    s_asleep = false;
    return bring_up_all();
}

bool asleep() { return s_asleep; }

void set_verbose(bool on) { s_verbose = on; }
bool verbose()            { return s_verbose; }

} // namespace tof

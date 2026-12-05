/* =========================================================
 * Module  : battery (service)
 * Purpose : See battery.h.
 * ========================================================= */
#include "services/battery.h"
#include "drivers/fuel_gauge.h"
#include "core/clock.h"

#include "esp_log.h"

static const char* TAG = "battery";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t READ_EVERY_MS = 5000;
constexpr uint32_t RETRY_INIT_MS = 10000;
constexpr float    SMOOTH_ALPHA  = 0.3f;   // light smoothing of voltage

// Protection thresholds for a 1-cell LiPo (under light load).
// Hysteresis avoids flipping between levels.
constexpr float LOW_V           = 3.50f;
constexpr float CRITICAL_V      = 3.30f;
constexpr float RECOVER_MARGIN  = 0.10f;

// Sanity limits: outside these the reading is treated as invalid.
constexpr float MIN_PLAUSIBLE_V = 2.5f;
constexpr float MAX_PLAUSIBLE_V = 4.5f;

// v1 voltage -> % curve (kept as cross-check)
struct Point { float v; float pct; };
constexpr Point CURVE[] = {
    {3.00f, 0}, {3.50f, 10}, {3.60f, 20}, {3.65f, 30}, {3.70f, 40},
    {3.75f, 50}, {3.80f, 60}, {3.90f, 70}, {3.95f, 80}, {4.05f, 90},
    {4.20f, 100},
};

float curve_lookup(float v)
{
    constexpr int N = sizeof(CURVE) / sizeof(CURVE[0]);
    if (v <= CURVE[0].v)     return 0;
    if (v >= CURVE[N - 1].v) return 100;
    for (int i = 0; i < N - 1; ++i) {
        if (v <= CURVE[i + 1].v) {
            float t = (v - CURVE[i].v) / (CURVE[i + 1].v - CURVE[i].v);
            return CURVE[i].pct + t * (CURVE[i + 1].pct - CURVE[i].pct);
        }
    }
    return 0;
}

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
bool   s_ok = false;
bool   s_verbose = true;      // ON during validation (Step 4)
float  s_volts = 0;
float  s_soc = -1;
float  s_curve = -1;
battery::Level s_level = battery::Level::Unknown;
uint32_t s_last_read = 0;
uint32_t s_last_retry = 0;

void update_level()
{
    using battery::Level;
    Level prev = s_level;

    switch (s_level) {
        case Level::Unknown:
        case Level::Ok:
            if (s_volts < CRITICAL_V)      s_level = Level::Critical;
            else if (s_volts < LOW_V)      s_level = Level::Low;
            else                           s_level = Level::Ok;
            break;
        case Level::Low:
            if (s_volts < CRITICAL_V)                       s_level = Level::Critical;
            else if (s_volts > LOW_V + RECOVER_MARGIN)      s_level = Level::Ok;
            break;
        case Level::Critical:
            if (s_volts > CRITICAL_V + RECOVER_MARGIN)      s_level = Level::Low;
            break;
    }
    if (s_level != prev) {
        ESP_LOGW(TAG, "Level %s -> %s (%.3f V)",
                 battery::name(prev), battery::name(s_level), s_volts);
    }
}

void read_now()
{
    fuel_gauge::Raw r;
    if (!fuel_gauge::read_raw(r)) {
        ESP_LOGE(TAG, "Gauge read failed");
        s_ok = false;
        s_level = battery::Level::Unknown;
        return;
    }

    float v = fuel_gauge::volts(r.vcell);
    float soc = fuel_gauge::soc_percent(r.soc);

    if (v < MIN_PLAUSIBLE_V || v > MAX_PLAUSIBLE_V) {
        // Log first occurrence, then every 10 minutes (avoid log flooding)
        static uint32_t last_warn = 0;
        static bool warned = false;
        if (!warned || clock_ms::elapsed(last_warn, 600000)) {
            warned = true;
            last_warn = clock_ms::now();
            ESP_LOGW(TAG, "Implausible VCELL raw=0x%04X (%.3f V), ignored "
                          "(gauge not measuring the cell; see Step 4 notes)", r.vcell, v);
        }
        s_level = battery::Level::Unknown;
        return;
    }

    s_volts = (s_volts == 0) ? v : s_volts + SMOOTH_ALPHA * (v - s_volts);
    s_soc   = soc;
    s_curve = curve_lookup(s_volts);
    update_level();

    if (s_verbose) {
        ESP_LOGI(TAG, "VCELL raw=0x%04X -> %.3f V (smoothed %.3f) | gauge SOC %.1f%% "
                      "(raw 0x%04X) | v1 curve %.0f%% | %s",
                 r.vcell, v, s_volts, soc, r.soc, s_curve, battery::name(s_level));
    }
}

} // namespace

namespace battery {

bool init()
{
    s_ok = fuel_gauge::init();
    s_last_retry = clock_ms::now();
    if (s_ok) read_now();
    return s_ok;
}

void update()
{
    uint32_t now = clock_ms::now();
    if (!s_ok) {
        if ((now - s_last_retry) >= RETRY_INIT_MS) {
            s_last_retry = now;
            s_ok = fuel_gauge::init();
        }
        return;
    }
    if ((now - s_last_read) >= READ_EVERY_MS) {
        s_last_read = now;
        read_now();
    }
}

float volts()         { return s_volts; }
float gauge_soc()     { return s_soc; }
float curve_percent() { return s_curve; }
Level level()         { return s_level; }

uint8_t percent()
{
    // Until validated, use the gauge SOC if it looks sane, else the curve.
    float p = (s_soc >= 0 && s_soc <= 100) ? s_soc : s_curve;
    if (p < 0) return 0;
    if (p > 100) return 100;
    return static_cast<uint8_t>(p + 0.5f);
}

const char* name(Level l)
{
    switch (l) {
        case Level::Ok:       return "OK";
        case Level::Low:      return "LOW";
        case Level::Critical: return "CRITICAL";
        default:              return "UNKNOWN";
    }
}

void set_verbose(bool on) { s_verbose = on; }
bool verbose()            { return s_verbose; }

bool quick_start()
{
    bool ok = fuel_gauge::quick_start();
    ESP_LOGW(TAG, "Gauge quick-start %s (SOC re-estimates in ~1 s)", ok ? "sent" : "FAILED");
    return ok;
}

} // namespace battery

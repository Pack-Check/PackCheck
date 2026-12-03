/* =========================================================
 * Module  : buzzer (driver)
 * Purpose : Non-blocking beep sequencer. See buzzer.h.
 * ========================================================= */
#include "drivers/buzzer.h"
#include "board/board_pins.h"
#include "core/clock.h"

#include <cstdint>
#include "driver/gpio.h"
#include "esp_log.h"

static const char* TAG = "buzzer";

namespace {

// ---------------------------------------------------------
// SECTION: Pattern tables
// Each step = sound on for on_ms, then silence for off_ms.
// ---------------------------------------------------------
struct Step { uint16_t on_ms; uint16_t off_ms; };

struct PatternDef {
    const Step* steps;
    uint8_t     count;
    bool        repeat;
};

constexpr Step CONFIRM_STEPS[] = { {80, 0} };
constexpr Step ERROR_STEPS[]   = { {60, 60}, {60, 60}, {60, 0} };
constexpr Step ALERT_STEPS[]   = { {200, 200}, {200, 3000} };   // v1 timing

PatternDef def_for(buzzer::Pattern p)
{
    switch (p) {
        case buzzer::Pattern::Confirm:   return { CONFIRM_STEPS, 1, false };
        case buzzer::Pattern::Error:     return { ERROR_STEPS,   3, false };
        case buzzer::Pattern::TaskAlert: return { ALERT_STEPS,   2, true  };
        default:                         return { nullptr, 0, false };
    }
}

// ---------------------------------------------------------
// SECTION: Sequencer state
// ---------------------------------------------------------
buzzer::Pattern s_pattern = buzzer::Pattern::None;
PatternDef      s_def = {};
uint8_t         s_step = 0;
bool            s_sounding = false;
uint32_t        s_phase_start = 0;

void set_output(bool on)
{
    gpio_set_level(pins::BUZZER, on ? 1 : 0);
    s_sounding = on;
}

void start_step(uint8_t idx)
{
    s_step = idx;
    s_phase_start = clock_ms::now();
    set_output(true);
}

} // namespace

namespace buzzer {

// ---------------------------------------------------------
// SECTION: Public API
// ---------------------------------------------------------
bool init()
{
    gpio_config_t cfg = {};
    cfg.pin_bit_mask = 1ULL << pins::BUZZER;
    cfg.mode         = GPIO_MODE_INPUT_OUTPUT;   // input enabled so we can read the level back
    cfg.pull_up_en   = GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type    = GPIO_INTR_DISABLE;

    if (gpio_config(&cfg) != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config failed");
        return false;
    }
    set_output(false);
    ESP_LOGI(TAG, "Ready on GPIO%d (read back = %d, expect 0)",
             (int)pins::BUZZER, gpio_get_level(pins::BUZZER));
    return true;
}

void play(Pattern p)
{
    if (p == Pattern::None) { stop(); return; }

    // Restarting the same repeating alert would reset its rhythm; skip.
    if (p == s_pattern && s_def.repeat) return;

    s_pattern = p;
    s_def = def_for(p);
    start_step(0);
}

void stop()
{
    set_output(false);
    s_pattern = Pattern::None;
    s_def = {};
}

void force(bool on)
{
    s_pattern = Pattern::None;
    s_def = {};
    set_output(on);
    ESP_LOGW(TAG, "DIAG: GPIO%d forced %s (read back = %d)",
             (int)pins::BUZZER, on ? "HIGH" : "LOW", gpio_get_level(pins::BUZZER));
}

bool is_playing()   { return s_pattern != Pattern::None; }
Pattern current()   { return s_pattern; }

// ---------------------------------------------------------
// SECTION: Sequencer tick
// ---------------------------------------------------------
void update()
{
    if (s_pattern == Pattern::None || s_def.count == 0) return;

    const Step& st = s_def.steps[s_step];
    uint32_t now = clock_ms::now();

    if (s_sounding) {
        if ((now - s_phase_start) >= st.on_ms) {
            set_output(false);
            s_phase_start = now;
        }
        return;
    }

    // Silent part of the step
    if ((now - s_phase_start) < st.off_ms) return;

    uint8_t next = s_step + 1;
    if (next < s_def.count) {
        start_step(next);
    } else if (s_def.repeat) {
        start_step(0);
    } else {
        stop();
    }
}

} // namespace buzzer

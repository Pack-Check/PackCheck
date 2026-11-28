/* =========================================================
 * Module  : heartbeat
 * Purpose : 1 s alive message + watchdog feed.
 * ========================================================= */
#include "core/heartbeat.h"
#include "core/system_info.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"

static const char* TAG = "heartbeat";

namespace {

constexpr uint32_t PERIOD_MS   = 1000;
constexpr uint32_t STACK_BYTES = 3072;
constexpr UBaseType_t PRIORITY = 1;     // lowest useful priority

// ---------------------------------------------------------
// SECTION: Task body
// Handles: log line every second, watchdog feed
// ---------------------------------------------------------
void heartbeat_task(void*)
{
    // Watch this task: if it stops feeding for 10 s, the chip reboots.
    esp_task_wdt_add(nullptr);

    TickType_t last_wake = xTaskGetTickCount();
    uint32_t beat = 0;

    for (;;) {
        esp_task_wdt_reset();

        uint32_t uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
        ESP_LOGI(TAG, "#%lu up %lus | RAM %u KB (min %u KB) | PSRAM %u KB",
                 (unsigned long)++beat,
                 (unsigned long)uptime_s,
                 (unsigned)(system_info::free_internal_ram() / 1024),
                 (unsigned)(system_info::min_free_internal_ram() / 1024),
                 (unsigned)(system_info::free_psram() / 1024));

        // Fixed-rate sleep: CPU is free (and can idle) between beats.
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PERIOD_MS));
    }
}

} // namespace

namespace heartbeat {

bool start()
{
    BaseType_t ok = xTaskCreate(heartbeat_task, "heartbeat",
                                STACK_BYTES, nullptr, PRIORITY, nullptr);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "Failed to create heartbeat task");
        return false;
    }
    return true;
}

} // namespace heartbeat

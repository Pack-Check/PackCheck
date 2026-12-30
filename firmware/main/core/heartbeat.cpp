/* =========================================================
 * Module  : heartbeat
 * Purpose : 10 s alive message (diagnostics only).
 * Notes   : Does NOT feed the watchdog any more; the app task
 *           does that every 10 ms. A 10 s heartbeat feeding a
 *           10 s watchdog would trip it.
 * ========================================================= */
#include "core/heartbeat.h"
#include "core/system_info.h"
#include "core/power.h"
#include "net/mqtt_link.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char* TAG = "heartbeat";

namespace {

constexpr uint32_t PERIOD_MS   = 10000;   // every 10 s (was 1 s in Step 1)
constexpr uint32_t IDLE_PERIOD_MS = 60000; // cart IDLE (CPU sleeping): every 60 s
constexpr uint32_t STACK_BYTES = 3072;
constexpr UBaseType_t PRIORITY = 1;     // lowest useful priority

// ---------------------------------------------------------
// SECTION: Task body
// Handles: log line every 10 s
// ---------------------------------------------------------
void heartbeat_task(void*)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t beat = 0;

    for (;;) {
        uint32_t uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
        mqtt_link::Stats ms = mqtt_link::stats();
        ESP_LOGI(TAG, "#%lu up %lus | RAM %u KB (min %u KB, max %u KB) | PSRAM %u KB | MQTT %s c=%lu d=%lu q=%lu ef=%lu dr=%lu",
                 (unsigned long)++beat,
                 (unsigned long)uptime_s,
                 (unsigned)(system_info::free_internal_ram() / 1024),
                 (unsigned)(system_info::min_free_internal_ram() / 1024),
                 (unsigned)(system_info::largest_free_internal_ram() / 1024),
                 (unsigned)(system_info::free_psram() / 1024),
                 mqtt_link::name(mqtt_link::state()),
                 (unsigned long)ms.connects,
                 (unsigned long)ms.disconnects,
                 (unsigned long)ms.queued,
                 (unsigned long)ms.enqueue_failures,
                 (unsigned long)ms.dropped_oldest);

        // Fixed-rate sleep: CPU is free (and can idle) between beats.
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(power::sleep_allowed() ? IDLE_PERIOD_MS : PERIOD_MS));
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

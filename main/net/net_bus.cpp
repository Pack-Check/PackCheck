/* =========================================================
 * Module  : net_bus (net)
 * Purpose : See net_bus.h.
 * ========================================================= */
#include "net/net_bus.h"

#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "net_bus";

namespace {
constexpr int STATUS_QUEUE  = 8;
constexpr int COMMAND_QUEUE = 4;
QueueHandle_t s_status = nullptr;
QueueHandle_t s_cmd = nullptr;
TaskHandle_t  s_app = nullptr;
}

namespace net_bus {

bool init()
{
    if (s_status) return true;
    s_status = xQueueCreate(STATUS_QUEUE, sizeof(Status));
    s_cmd = xQueueCreate(COMMAND_QUEUE, sizeof(Command));
    if (!s_status || !s_cmd) {
        ESP_LOGE(TAG, "Queue create failed");
        return false;
    }
    return true;
}

void set_app_task(void* t) { s_app = static_cast<TaskHandle_t>(t); }

bool post_status(const Status& s)
{
    if (!s_status) return false;
    if (xQueueSend(s_status, &s, 0) == pdTRUE) return true;
    // Full (network slow / offline): drop the oldest, keep the newest.
    Status old;
    xQueueReceive(s_status, &old, 0);
    return xQueueSend(s_status, &s, 0) == pdTRUE;
}

bool next_command(Command& out)  { return s_cmd && xQueueReceive(s_cmd, &out, 0) == pdTRUE; }
bool next_status(Status& out)    { return s_status && xQueueReceive(s_status, &out, 0) == pdTRUE; }

bool post_command(const Command& c)
{
    if (!s_cmd) return false;
    if (xQueueSend(s_cmd, &c, 0) == pdTRUE) {
        if (s_app) xTaskNotifyGive(s_app);     // wake a sleeping app task at once
        return true;
    }
    ESP_LOGW(TAG, "Command queue full: message dropped");
    return false;
}

namespace {
std::atomic<bool> s_app_idle{false};
std::atomic<bool> s_ota_busy{false};
std::atomic<int>  s_ota_pct{0};
std::atomic<bool> s_app_sleeping{false};
}

void set_app_idle(bool v)   { s_app_idle = v; }
bool app_idle()             { return s_app_idle; }
void set_ota_busy(bool v)   { s_ota_busy = v; }
bool ota_busy()             { return s_ota_busy; }
void set_ota_progress(int v){ s_ota_pct = v; }
int  ota_progress()         { return s_ota_pct; }
void set_app_sleeping(bool v){ s_app_sleeping = v; }
bool app_sleeping()         { return s_app_sleeping; }

} // namespace net_bus

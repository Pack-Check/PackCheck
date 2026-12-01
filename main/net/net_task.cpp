/* =========================================================
 * Module  : net_task (net)
 * Purpose : See net_task.h.
 * ========================================================= */
#include "net/net_task.h"
#include "net/wifi.h"
#include "net/mqtt_link.h"
#include "net/ota.h"
#include "net/console.h"
#include "net/net_bus.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "net";

namespace {

constexpr uint32_t    TICK_MS     = 50;
constexpr uint32_t    IDLE_TICK_MS = 250;   // cart IDLE: CPU may sleep longer between ticks
constexpr uint32_t    STACK_BYTES = 6144;   // setup scan list + logging
constexpr UBaseType_t PRIORITY    = 4;      // below app task, Wi-Fi driver runs higher
constexpr BaseType_t  CORE        = 0;

void net_loop(void*)
{
    if (!wifi::init()) {
        ESP_LOGE(TAG, "Wi-Fi init failed: network disabled");
        vTaskDelete(nullptr);
    }
    mqtt_link::init();
    for (;;) {
        wifi::update();
        mqtt_link::update();
        ota::update();
        vTaskDelay(pdMS_TO_TICKS(net_bus::app_sleeping() ? IDLE_TICK_MS : TICK_MS));
    }
}

} // namespace

namespace net_task {

bool start()
{
    console::start();               // USB commands: provision / show / clear
    if (xTaskCreatePinnedToCore(net_loop, "net", STACK_BYTES, nullptr,
                                PRIORITY, nullptr, CORE) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create net task");
        return false;
    }
    ESP_LOGI(TAG, "Net task running (core %d)", (int)CORE);
    return true;
}

} // namespace net_task

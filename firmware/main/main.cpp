/* =========================================================
 * Module  : main (entry point)
 * Purpose : Bring the system up in a fixed, logged order.
 * Step    : 12 - + power saving (light sleep when idle, sensors on demand)
 * Notes   : Later steps add: drivers -> services -> connectivity
 *           task -> app task. Keep this file short; it only
 *           wires modules together, it holds no logic.
 * ========================================================= */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "board/board_pins.h"
#include "core/system_info.h"
#include "core/heartbeat.h"
#include "core/app_task.h"
#include "core/power.h"
#include "net/net_task.h"
#include "net/net_bus.h"
#include "net/cart_config.h"
#include "net/ota.h"
#include "services/beacons.h"
#include "services/ble_scan.h"
#include "services/floor_detect.h"
#include "services/floor_history.h"

static const char* TAG = "main";

// ---------------------------------------------------------
// SECTION: Persistent storage (NVS)
// Handles: settings, calibration, credentials (later steps)
// ---------------------------------------------------------
static void init_storage()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // Layout changed or partition full: wipe and start clean.
        ESP_LOGW(TAG, "NVS needs erase (%s), erasing", esp_err_to_name(err));
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "Storage ready");
}

// ---------------------------------------------------------
// SECTION: Entry point
// ---------------------------------------------------------
extern "C" void app_main(void)
{
    system_info::log_boot_banner();

    init_storage();
    cart_config::init();            // cart ID + broker (USB provisioning)
    net_bus::init();                // app <-> network queues, before both tasks
    beacons::init();                // beacon list (MAC -> floor) from NVS
    floor_history::init();          // floor diary (flash) + boot counter
    floor_detect::init();           // last floor + threshold from NVS
    ota::init();                    // update result + trial-firmware check (confirmed on MQTT connect)

    power::init();                  // light sleep + wake sources (CPU stays awake until the app is idle)

    if (!heartbeat::start()) {
        ESP_LOGE(TAG, "Startup failed: heartbeat");
    }

    if (!ble_scan::start()) {       // before the app task: it reads the beacon table
        ESP_LOGE(TAG, "Startup failed: BLE (floor stays unknown)");
    }

    if (!app_task::start()) {
        ESP_LOGE(TAG, "Startup failed: app task");
    }

    if (!net_task::start()) {
        ESP_LOGE(TAG, "Startup failed: net task");
    }


    ESP_LOGI(TAG, "Startup complete");
    // app_main may return; the tasks it started keep running.
}

/* =========================================================
 * Module  : system_info
 * Purpose : Boot banner and memory/reset helpers.
 * ========================================================= */
#include "core/system_info.h"

#include "esp_log.h"
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"

#if CONFIG_SPIRAM
#include "esp_psram.h"
#endif

static const char* TAG = "sysinfo";

namespace system_info {

// ---------------------------------------------------------
// SECTION: Reset reason
// ---------------------------------------------------------
const char* reset_reason_text()
{
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:   return "POWER_ON";
        case ESP_RST_EXT:       return "EXTERNAL_PIN";
        case ESP_RST_SW:        return "SOFTWARE";
        case ESP_RST_PANIC:     return "CRASH";
        case ESP_RST_INT_WDT:   return "INTERRUPT_WATCHDOG";
        case ESP_RST_TASK_WDT:  return "TASK_WATCHDOG";
        case ESP_RST_WDT:       return "OTHER_WATCHDOG";
        case ESP_RST_DEEPSLEEP: return "DEEP_SLEEP_WAKE";
        case ESP_RST_BROWNOUT:  return "BROWNOUT";
        default:                return "UNKNOWN";
    }
}

bool last_reset_was_fault()
{
    switch (esp_reset_reason()) {
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
        case ESP_RST_BROWNOUT:
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------
// SECTION: Memory
// ---------------------------------------------------------
size_t free_internal_ram()         { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL); }
size_t min_free_internal_ram()     { return heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL); }
size_t largest_free_internal_ram() { return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL); }
size_t free_psram()                { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM); }

// ---------------------------------------------------------
// SECTION: Boot banner
// ---------------------------------------------------------
void log_boot_banner()
{
    const esp_app_desc_t* app = esp_app_get_description();

    esp_chip_info_t chip;
    esp_chip_info(&chip);

    uint32_t flash_bytes = 0;
    esp_flash_get_size(nullptr, &flash_bytes);

    size_t psram_bytes = 0;
#if CONFIG_SPIRAM
    psram_bytes = esp_psram_get_size();
#endif

    ESP_LOGI(TAG, "==================================================");
    ESP_LOGI(TAG, " PackCheck cart firmware");
    ESP_LOGI(TAG, " Version     : %s", app->version);
    ESP_LOGI(TAG, " Built       : %s %s", app->date, app->time);
    ESP_LOGI(TAG, " ESP-IDF     : %s", app->idf_ver);
    ESP_LOGI(TAG, " Chip        : ESP32-S3 rev %d.%d, %d cores",
             chip.revision / 100, chip.revision % 100, chip.cores);
    ESP_LOGI(TAG, " Flash       : %lu MB", (unsigned long)(flash_bytes / (1024 * 1024)));
    ESP_LOGI(TAG, " PSRAM       : %u MB", (unsigned)(psram_bytes / (1024 * 1024)));
    ESP_LOGI(TAG, " Free RAM    : %u KB internal, %u KB PSRAM",
             (unsigned)(free_internal_ram() / 1024), (unsigned)(free_psram() / 1024));
    ESP_LOGI(TAG, " Last reset  : %s", reset_reason_text());
    ESP_LOGI(TAG, "==================================================");

    if (last_reset_was_fault()) {
        ESP_LOGW(TAG, "Previous run ended in a FAULT (%s). Core dump may be in flash.",
                 reset_reason_text());
    }
}

} // namespace system_info

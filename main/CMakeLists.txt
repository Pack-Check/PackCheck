# =========================================================
# Main component. Each layer lives in its own subfolder.
# New folders are added to SRC_DIRS as the layers are built.
# =========================================================
idf_component_register(
    SRC_DIRS     "." "core" "drivers" "services" "ui" "ui/fonts" "app"
    INCLUDE_DIRS "."
    REQUIRES     nvs_flash
                 esp_system
                 esp_timer
                 esp_app_format
                 app_update
                 esp_psram
                 spi_flash
                 esp_hw_support
                 esp_driver_gpio
                 esp_driver_i2c
                 esp_driver_spi
                 heap
                 log
                 freertos
)

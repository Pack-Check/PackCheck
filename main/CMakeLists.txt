# =========================================================
# Main component. Each layer lives in its own subfolder.
# New folders are added to SRC_DIRS as the layers are built.
# =========================================================
idf_component_register(
    SRC_DIRS     "." "core" "drivers" "services" "ui" "ui/fonts" "app" "net"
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
                 esp_wifi
                 esp_netif
                 esp_event
                 esp_http_server
                 lwip
                 esp_driver_uart
                 esp-tls
                 bt
                 app_update
                 esp_https_ota
                 esp_pm
                 mbedtls
                 heap
                 log
                 freertos
)

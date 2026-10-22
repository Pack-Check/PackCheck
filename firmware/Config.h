#ifndef CONFIG_H
#define CONFIG_H

// =====================================================
// CART IDENTITY
// =====================================================
#define CART_ID          "cart01"
#define OTA_HOSTNAME     "cart01"
#define OTA_PASSWORD     "7619"

// =====================================================
// WIFI
// =====================================================
#define WIFI_SETUP_BUTTON  17

// =====================================================
// MQTT (HiveMQ Cloud)
// =====================================================
#define MQTT_SERVER  "d6e2ff4a97ca426198e5342ae8174303.s1.eu.hivemq.cloud"
#define MQTT_PORT    8883

#define MQTT_STATUS_TOPIC  "packcheck/v1/cart/" CART_ID "/status"
#define MQTT_TASK_TOPIC    "packcheck/v1/cart/" CART_ID "/task"
#define MQTT_FLOOR_TOPIC   "packcheck/v1/cart/" CART_ID "/floor"
#define MQTT_MODE_TOPIC    "packcheck/v1/cart/" CART_ID "/mode"

#define MQTT_PUBLISH_INTERVAL_MS  10000

// =====================================================
// UART / DWIN Display
// =====================================================
#define DWIN_SERIAL    Serial2
#define DWIN_RX_PIN    4
#define DWIN_TX_PIN    5
#define DWIN_BAUDRATE  115200

// =====================================================
// HARDWARE PINS
// =====================================================
#define ACCEPT_BUTTON_PIN       16
#define DISPLAY_WAKE_BUTTON_PIN 18
#define DISPLAY_POWER_PIN        6

// =====================================================
// I2C
// =====================================================
#define I2C_SDA  1
#define I2C_SCL  2

// =====================================================
// VL53L0X (Time-of-Flight) Sensors
// =====================================================
#define TOF1_XSHUT_PIN  14
#define TOF2_XSHUT_PIN  15

#define TOF1_ADDRESS  0x30
#define TOF2_ADDRESS  0x29

// Noise reduction
#define TOF_TIMING_BUDGET_US   66000  // 66 ms per reading (default 33 ms)
#define TOF_MEDIAN_WINDOW          5  // median of last N samples (removes spikes)
#define TOF_EMA_ALPHA           0.3f  // 0.1 = very smooth/slow, 0.5 = fast/noisy
#define TOF_MAX_VALID_MM        2000  // readings above this are treated as invalid

// Occupancy detection thresholds (mm)
#define TOF_FAR_OCCUPIED_THRESHOLD   100
#define TOF_NEAR_OCCUPIED_THRESHOLD   70

// =====================================================
// MPU6050
// =====================================================
#define MPU6050_ADDRESS  0x68

// =====================================================
// DISPLAY PAGES
// =====================================================
#define PAGE_BOOT               0
#define PAGE_HOME_OFFLINE       1
#define PAGE_NEW_REQUEST        2
#define PAGE_ACTIVE_TASK        3
#define PAGE_COMPLETED          4
#define PAGE_HOME_ONLINE        6
#define PAGE_DIAGNOSTIC         7
#define PAGE_CALIBRATION_ALERT  8
#define PAGE_SENSORS_FAILED     9

// Auto-return from completed page (ms)
#define PAGE04_AUTO_RETURN_MS  5000

// =====================================================
// VIRTUAL POINTERS (VPs) – Text Display
// =====================================================

// Page 01 / Page 06
#define VP_FLOOR    0x1000
#define VP_BATTERY  0x1010
#define VP_CART_ID  0x1020
#define VP_STATUS   0x1030

// Page 03
#define VP_DESCRIPTION  0x3000

// =====================================================
// VIRTUAL POINTERS (VPs) – Diagnostic / Calibration
// =====================================================
#define VP_DIAGNOSTIC_ALERT  0x5020
#define VP_TOF1              0x5030
#define VP_TOF2              0x5040
#define VP_MPU6050           0x5050
#define VP_CONFIG_STATUS     0x5110

// =====================================================
// VIRTUAL POINTERS (VPs) – Return Keys
// =====================================================
#define VP_PACKCHECK        0x1050
#define VP_ACCEPT_REQUEST   0x2000
#define VP_COMPLETE_TASK    0x3010
#define VP_RETURN_HOME      0x4000
#define VP_CLOSE            0x5000
#define VP_CONFIGURE_SENSOR 0x5100

// =====================================================
// KEY VALUES
// =====================================================
#define KEY_PRESSED  0x0001

// =====================================================
// MOTION DETECTION
// =====================================================
#define MOTION_THRESHOLD  0.25f

// =====================================================
// CALIBRATION
// =====================================================
#define TOF_CALIBRATION_SAMPLES  200

// Maximum allowable change in mounting angle before re-calibration
#define TILT_TOLERANCE_DEGREES  100.0f

#include <Arduino.h>

#endif  // CONFIG_H
/* =========================================================
 * Module  : board_pins
 * Purpose : Every GPIO used by PackCheck, in ONE place.
 * Board   : Dev board, ESP32-S3 N16R8 (wiring as in v1 Config.h)
 * Notes   : When the production PCB arrives, add a new block
 *           for it and switch with PACKCHECK_BOARD. No other
 *           file may hard-code a pin number.
 *
 *           Reserved on this board, never use:
 *             GPIO 19/20      native USB
 *             GPIO 26-32      SPI flash
 *             GPIO 33-37      octal PSRAM
 *             GPIO 43/44      console UART (UART port)
 *             GPIO 0          BOOT button / strapping
 * ========================================================= */
#pragma once

#include "driver/gpio.h"

#define PACKCHECK_BOARD_DEVKIT 1
#define PACKCHECK_BOARD        PACKCHECK_BOARD_DEVKIT

#if PACKCHECK_BOARD == PACKCHECK_BOARD_DEVKIT

namespace pins {

// ---------------------------------------------------------
// SECTION: I2C bus (VL53L0X x2, MPU6050)
// ---------------------------------------------------------
constexpr gpio_num_t I2C_SDA        = GPIO_NUM_1;
constexpr gpio_num_t I2C_SCL        = GPIO_NUM_2;

// ---------------------------------------------------------
// SECTION: Second I2C bus, fuel gauge only (MAX17048)
//   On the shared bus the gauge module made the MPU6050 disappear.
//   The module's VCC must be on 3.3 V: it feeds this bus's pull-ups.
// ---------------------------------------------------------
constexpr gpio_num_t GAUGE_SDA      = GPIO_NUM_40;
constexpr gpio_num_t GAUGE_SCL      = GPIO_NUM_41;

// ---------------------------------------------------------
// SECTION: TOF sensor shutdown lines (used to assign addresses)
// ---------------------------------------------------------
constexpr gpio_num_t TOF1_XSHUT     = GPIO_NUM_14;
constexpr gpio_num_t TOF2_XSHUT     = GPIO_NUM_15;

// ---------------------------------------------------------
// SECTION: Motion sensor interrupt (MPU6050 INT, push-pull, HIGH = motion)
//   Wakes the CPU from light sleep when the parked cart is moved.
// ---------------------------------------------------------
constexpr gpio_num_t MPU_INT        = GPIO_NUM_13;

// ---------------------------------------------------------
// SECTION: Buttons (active LOW, internal pull-up)
// ---------------------------------------------------------
constexpr gpio_num_t BTN_ACCEPT          = GPIO_NUM_16;
constexpr gpio_num_t BTN_WIFI_SETUP      = GPIO_NUM_17;
constexpr gpio_num_t BTN_DISPLAY_WAKE    = GPIO_NUM_18;
constexpr gpio_num_t BTN_CALIBRATION     = GPIO_NUM_4;
constexpr gpio_num_t BTN_CALIBRATION_PG  = GPIO_NUM_5;

// ---------------------------------------------------------
// SECTION: Outputs
// ---------------------------------------------------------
constexpr gpio_num_t BUZZER         = GPIO_NUM_7;
constexpr gpio_num_t DISPLAY_POWER  = GPIO_NUM_6;   // HIGH = display ON

// ---------------------------------------------------------
// SECTION: TFT (ILI9341, SPI, 240x320)
// ---------------------------------------------------------
constexpr gpio_num_t TFT_MOSI       = GPIO_NUM_11;
constexpr gpio_num_t TFT_SCLK       = GPIO_NUM_12;
constexpr gpio_num_t TFT_CS         = GPIO_NUM_10;
constexpr gpio_num_t TFT_DC         = GPIO_NUM_9;
constexpr gpio_num_t TFT_RST        = GPIO_NUM_8;

} // namespace pins

#else
#error "Unknown PACKCHECK_BOARD"
#endif

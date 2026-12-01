/* =========================================================
 * Module  : ui
 * Purpose : The screen: which page is shown, when the display is
 *           powered, and the data on it.
 * Threads : The public functions are called from the APP TASK
 *           only. Drawing and SPI run in a separate UI task, so a
 *           page change (~31 ms) or a power-up (~350 ms) never
 *           delays sensors or buttons.
 * Power   : (user requirement: screen off whenever not needed)
 *             Home       off after 30 s     (DISPLAY_WAKE turns on)
 *             Request    stays on until ACCEPT
 *             Task       off 60 s after ACCEPT (ACCEPT wakes it again)
 *             Completed  stays on (task logic: ACCEPT or 5 s -> Home)
 *             Updating   off; woken by button/movement for 15 s
 *             Calibration / NeedsCalibration / SensorFault: stay on
 *             (also in the middle of a task: faults always show)
 * Origin  : v1 DisplayManager / DisplayPowerManager / TFTDisplay.
 * ========================================================= */
#pragma once

#include "ui/ui_model.h"

namespace ui {

bool init();                       // start UI task, show Boot page
void update();                     // call every 10 ms (timeouts, live data)

// Pages
void show_home();
void show_request(const TaskInfo& t);
void show_task(const TaskInfo& t);
void show_completed();
void show_calibration();
void show_needs_calibration(bool position_changed);
void show_sensor_fault(const char* what);
Page page();

// DISPLAY_WAKE button: power on, restart the off-timer.
void wake();
bool screen_on();
// The next page change keeps the screen as it is (off stays off).
void quiet_next();

// Status from other modules (Wi-Fi and BLE floor come in later steps)
void set_floor(int floor);         // -1 = unknown
void set_wifi(WifiView w);
void set_mqtt(MqttView m);
void set_maintenance(bool on);
void show_wifi_setup(const char* hotspot, const char* password);
// Firmware update: page set WITHOUT switching the screen on;
// wake() (button or movement) shows it for 15 s.
void show_updating();
void set_update_progress(int pct);
void set_calibration_result(bool ok, const char* message);
// Task page hint: 0 "Collect the bags", 1 "Deliver the bags"
void set_task_stage(uint8_t stage);

const char* name(Page p);

} // namespace ui

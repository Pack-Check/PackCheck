/* =========================================================
 * Module  : ui_model (ui)
 * Purpose : Everything a page needs to draw itself, in one plain
 *           struct. The app task fills it, the UI task draws it.
 *           Pages never read sensors directly, so drawing can't
 *           race with the app task.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace ui {

enum class Page : uint8_t {
    Boot,              // logo while starting
    Home,              // floor, battery, Wi-Fi, cart status
    Request,           // new task: floor, room, type, "press ACCEPT"
    Task,              // accepted task in progress
    Completed,         // task done (shown 5 s)
    Calibration,       // technician: live sensors + calibrate
    NeedsCalibration,  // not calibrated / sensor position changed
    SensorFault,       // distance sensors not working
    WifiSetup,         // setup hotspot running: how to connect a phone
    Updating,          // firmware update running (screen only when woken)
};

enum class WifiView : uint8_t { NotSetUp, Connecting, Connected, WrongPassword };
enum class MqttView : uint8_t { NotProvisioned, Offline, Online };

struct TaskInfo {
    int  floor;        // destination floor
    char room[8];      // "304"
    char type[16];     // "Check-in", "Check-out", ...
};

enum class Occ : uint8_t { Unknown, Empty, Loaded, NotCalibrated };
enum class SensorView : uint8_t { Ok, NoTarget, Down, Waiting };
enum class CalResult : uint8_t { None, Ok, Failed };

struct Model {
    Page page;

    // Home / status bar
    int  floor;              // -1 = unknown
    WifiView wifi;
    MqttView mqtt;           // server link (arrows icon)
    bool maintenance;        // backend set MAINTENANCE
    int  battery_pct;        // -1 = unknown
    bool battery_low;
    Occ  occ;

    // Request / Task pages
    TaskInfo task;
    uint8_t  task_stage;      // Task page: 0 collect the bags, 1 deliver them

    // Calibration page
    SensorView sensor[2];    // TOF1 (far), TOF2 (near)
    int        mm[2];
    int        base_mm[2];   // calibrated empty distance, -1 = no target
    bool       cal_valid;
    bool       cal_running;
    int        cal_progress;
    CalResult  cal_result;
    char       cal_msg[48];

    // NeedsCalibration / SensorFault pages
    bool position_changed;
    char fault[40];

    // Wi-Fi setup page
    char setup_ap[24];       // hotspot name
    char setup_pass[16];     // hotspot password

    // Updating page
    int  update_pct;         // 0..100

    // Boot page
    char version[40];        // "v" + app version (up to 31 chars)
};

} // namespace ui

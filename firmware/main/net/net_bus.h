/* =========================================================
 * Module  : net_bus (net)
 * Purpose : The only connection between the app task (core 1)
 *           and the network side (core 0). Two queues:
 *             app -> net : Status   (what the cart reports)
 *             net -> app : Command  (what the backend asks)
 *           Plain structs, copied into the queue: no shared
 *           memory, no locks, no waiting on the network.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "logic/task_id.h"

namespace net_bus {

// ---------------------------------------------------------
// SECTION: Cart -> backend
// ---------------------------------------------------------
struct Status {
    char task_status[24];   // v1 names: IDLE, WAITING_FOR_ACCEPT, ...
    char task_id[logic::TASK_ID_SIZE];   // "" when idle
    bool occupied;
    bool moving;            // motion at send time; a change alone sends nothing
    int  floor;             // -1 = unknown (BLE step fills this)
    int  battery;           // percent in 5% steps, -1 = unknown
    char fault[16];         // NONE, CALIBRATION, SENSOR, MAINTENANCE
    char refused[16];       // "" or BUSY / NOT_READY / MAINTENANCE (one-shot)
};

// ---------------------------------------------------------
// SECTION: Backend -> cart
// ---------------------------------------------------------
enum class CmdType : uint8_t { Task, Cancel, Mode };

struct Command {
    CmdType type;
    // Task
    int  floor;
    char room[8];
    char task_type[16];
    char task_id[logic::TASK_ID_SIZE];   // Task and Cancel (never shortened: see logic/task_id.h)
    // Mode
    bool maintenance;
};

bool init();                              // create the queues (once, at start-up)
void set_app_task(void* task_handle);     // woken (task notification) on every command

// app task side
bool post_status(const Status& s);        // never blocks; false if full
bool next_command(Command& out);          // false if none

// net side
bool next_status(Status& out);
bool post_command(const Command& c);

// ---------------------------------------------------------
// SECTION: Shared flags (atomic, read from either side)
// ---------------------------------------------------------
void set_app_idle(bool idle);   // app: no task, parked, not calibrating
bool app_idle();
void set_ota_busy(bool busy);   // net: firmware download/install running
bool ota_busy();
void set_ota_progress(int pct); // 0..100
int  ota_progress();
void set_app_sleeping(bool s);  // app: IDLE, CPU sleeps between events (net side slows down)
bool app_sleeping();

} // namespace net_bus

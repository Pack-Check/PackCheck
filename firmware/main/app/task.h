/* =========================================================
 * Module  : task (app)
 * Purpose : The bellboy task state machine: a request arrives,
 *           the bellboy accepts, the cart picks up and delivers
 *           the bags, the task completes.
 * Origin  : v1 TaskManager.cpp, same states and names (the server
 *           already knows them):
 *
 *   IDLE --assign--> WAITING_FOR_ACCEPT --ACCEPT--> WAITING
 *   WAITING --cart moves--> IN_PROGRESS
 *   WAITING / IN_PROGRESS --bags loaded--> CART_REACHED_GUEST
 *   CART_REACHED_GUEST --bags unloaded--> completion window (5 s)
 *   window --ACCEPT, or 5 s without a press--> COMPLETED --> IDLE
 *
 *   Works for both directions:
 *     check-in : load at lobby, ride up, unload at room
 *     check-out: ride up empty, load at room, ride down, unload
 *
 *   Completion window (agreed behaviour):
 *     bags off (cart empty and still) -> completed page shows at
 *     once -> ACCEPT completes now; no press = completes by itself
 *     after 5 s -> home. ACCEPT before the bags are off never
 *     completes anything (it only shows the task again).
 *
 * Changes : - Bags put back (or the cart moves) inside the window
 *             cancels it and returns to the task (v1 completed
 *             anyway). Lifting one bag to rearrange it can no
 *             longer complete a task by mistake.
 *           - assign() refuses with a reason (Busy / NotReady) so
 *             the server can give the job to another cart.
 *           - Request beep stops after 60 s (page stays).
 *           - Pause: while the cart has a fault (position changed,
 *             sensors down, technician calibrating) the task is kept
 *             but frozen. After resuming with bags on the cart, the
 *             bags must be seen again before an unload counts (a
 *             technician may take them off to calibrate).
 *           - cancel() for the server (used by the MQTT step).
 *           - No manual "hold to complete": an accidental long
 *             press must never complete a task.
 * Notes   : Pure logic: no display, no buzzer. app_task turns the
 *           returned events into pages and beeps.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "services/occupancy.h"
#include "services/motion.h"
#include "logic/task_id.h"

namespace task {

enum class State {
    Idle,
    WaitingForAccept,
    Waiting,             // accepted, cart not moved yet
    InProgress,          // cart moving to the guest
    CartReachedGuest,    // bags on the cart (completion window lives here)
    Completed,           // passes straight on to IDLE
};

// Returned by update(). (assign/accept/confirm report through
// their return value instead.)
enum class Event {
    None,
    AlertTimeout,        // not accepted for 60 s: stop the beep
    Started,             // cart started moving
    Loaded,              // bags on the cart
    Unloading,           // bags off: completion window open (show completed page)
    UnloadCancelled,     // bags back / cart moved: window closed
    Completed,           // window ended without a press
    Finished,            // back to IDLE
};

enum class AssignResult { Ok, Busy, NotReady };

struct Info {
    int  floor;          // destination floor
    char room[8];
    char type[16];       // "Check-in", "Check-out", ...
    char id[logic::TASK_ID_SIZE];   // server taskId ("" if the server sent none)
};

void init();

// ready = cart can do tasks (calibrated, sensors ok, not in technician mode)
AssignResult assign(const Info& info, bool ready);
bool accept();                  // ACCEPT while waiting for accept
bool confirm_delivery();        // ACCEPT inside the completion window
bool cancel(const char* why);   // server cancelled (later: MQTT)

// Freeze / resume the task while the cart can't judge bags.
void set_paused(bool paused);
bool paused();

// Call every tick with the current sensor states.
Event update(occupancy::State occ, motion::State mot);

State       state();
bool        active();           // anything other than IDLE
bool        in_window();        // completion window open
const Info& info();
bool        confirmed_by_bellboy();   // last completion: ACCEPT (true) or timeout
const char* name(State s);      // v1 / server names
const char* name(Event e);
const char* name(AssignResult r);

} // namespace task

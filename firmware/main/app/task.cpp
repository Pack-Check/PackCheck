/* =========================================================
 * Module  : task (app)
 * Purpose : See task.h.
 * ========================================================= */
#include "app/task.h"
#include "core/clock.h"

#include <cstring>
#include "esp_log.h"

static const char* TAG = "task";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uint32_t WINDOW_MS    = 5000;    // completion window (v1: 5 s)
constexpr uint32_t ALERT_MAX_MS = 60000;   // request beep stops after this

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
task::State s_state = task::State::Idle;
task::Info  s_info = {};
uint32_t    s_since = 0;             // entered current state
uint32_t    s_window_since = 0;      // 0 = completion window closed
bool        s_alert_done = false;
bool        s_confirmed = false;
bool        s_paused = false;
bool        s_need_reload = false;   // after a pause: see bags again first

void go(task::State next)
{
    if (next == s_state) return;
    ESP_LOGI(TAG, "%s -> %s", task::name(s_state), task::name(next));
    s_state = next;
    s_since = clock_ms::now();
    s_window_since = 0;
}

} // namespace

namespace task {

void init()
{
    s_state = State::Idle;
    memset(&s_info, 0, sizeof s_info);
    s_since = clock_ms::now();
}

// ---------------------------------------------------------
// SECTION: Commands
// ---------------------------------------------------------
AssignResult assign(const Info& info, bool ready)
{
    if (s_state != State::Idle) {
        ESP_LOGW(TAG, "Request refused: busy (%s)", name(s_state));
        return AssignResult::Busy;
    }
    if (!ready) {
        ESP_LOGW(TAG, "Request refused: cart not ready (calibration / sensors)");
        return AssignResult::NotReady;
    }
    s_info = info;
    s_info.room[sizeof s_info.room - 1] = 0;
    s_info.type[sizeof s_info.type - 1] = 0;
    s_info.id[sizeof s_info.id - 1] = 0;
    s_alert_done = false;
    s_confirmed = false;
    s_need_reload = false;
    ESP_LOGI(TAG, "NEW REQUEST: floor %d, room %s, %s", s_info.floor, s_info.room, s_info.type);
    go(State::WaitingForAccept);
    return AssignResult::Ok;
}

bool accept()
{
    if (s_state != State::WaitingForAccept) return false;
    go(State::Waiting);
    return true;
}

bool confirm_delivery()
{
    if (s_state != State::CartReachedGuest || !s_window_since) return false;
    ESP_LOGI(TAG, "Completion confirmed with ACCEPT");
    s_confirmed = true;
    go(State::Completed);
    return true;
}

bool cancel(const char* why)
{
    if (s_state == State::Idle) return false;
    ESP_LOGW(TAG, "Cancelled in %s: %s", name(s_state), why ? why : "");
    go(State::Idle);
    return true;
}

void set_paused(bool p)
{
    if (p == s_paused) return;
    s_paused = p;
    s_window_since = 0;
    if (p) {
        if (s_state != State::Idle) ESP_LOGW(TAG, "Task PAUSED (cart fault / calibration) in %s", name(s_state));
        return;
    }
    if (s_state == State::Idle) return;
    s_need_reload = s_state == State::CartReachedGuest;
    ESP_LOGI(TAG, "Task RESUMED in %s%s", name(s_state),
             s_need_reload ? " (waiting to see the bags again)" : "");
}

bool paused() { return s_paused; }

// ---------------------------------------------------------
// SECTION: State machine
// ---------------------------------------------------------
Event update(occupancy::State occ, motion::State mot)
{
    uint32_t now = clock_ms::now();
    bool loaded = occ == occupancy::State::Occupied;
    bool empty  = occ == occupancy::State::Empty;
    bool moving = mot == motion::State::Moving;

    // Paused: hold the bag-dependent states (beep timeout still runs).
    if (s_paused && (s_state == State::Waiting || s_state == State::InProgress ||
                     s_state == State::CartReachedGuest)) return Event::None;

    switch (s_state) {
        case State::Idle:
            return Event::None;

        case State::WaitingForAccept:
            if (!s_alert_done && (now - s_since) >= ALERT_MAX_MS) {
                s_alert_done = true;
                ESP_LOGW(TAG, "Request not accepted for %lu s: beep off",
                         (unsigned long)(ALERT_MAX_MS / 1000));
                return Event::AlertTimeout;
            }
            return Event::None;

        case State::Waiting:
            // Bags already on (check-in at the lobby) count first, like v1.
            if (loaded) { go(State::CartReachedGuest); return Event::Loaded; }
            if (moving) { go(State::InProgress);       return Event::Started; }
            return Event::None;

        case State::InProgress:
            if (loaded) { go(State::CartReachedGuest); return Event::Loaded; }
            return Event::None;

        case State::CartReachedGuest:
            if (s_need_reload) {
                if (loaded) {
                    s_need_reload = false;
                    ESP_LOGI(TAG, "Bags seen again: unloading will complete the task");
                }
                return Event::None;
            }
            if (!s_window_since) {
                if (!empty || moving) return Event::None;
                s_window_since = now;
                ESP_LOGI(TAG, "Bags off: completed page, ACCEPT or %lu s",
                         (unsigned long)(WINDOW_MS / 1000));
                return Event::Unloading;
            }
            if (!empty || moving) {
                s_window_since = 0;
                ESP_LOGI(TAG, "Completion cancelled (bags back or cart moving)");
                return Event::UnloadCancelled;
            }
            if ((now - s_window_since) >= WINDOW_MS) {
                ESP_LOGI(TAG, "No ACCEPT in %lu s: completed automatically",
                         (unsigned long)(WINDOW_MS / 1000));
                s_confirmed = false;
                go(State::Completed);
                return Event::Completed;
            }
            return Event::None;

        case State::Completed:
            // Status is COMPLETED for one cycle (later: sent to the
            // server), then the cart is free again.
            go(State::Idle);
            return Event::Finished;
    }
    return Event::None;
}

// ---------------------------------------------------------
// SECTION: Queries
// ---------------------------------------------------------
State       state()                { return s_state; }
bool        active()               { return s_state != State::Idle; }
bool        in_window()            { return s_window_since != 0; }
const Info& info()                 { return s_info; }
bool        confirmed_by_bellboy() { return s_confirmed; }

const char* name(State s)
{
    switch (s) {
        case State::Idle:             return "IDLE";
        case State::WaitingForAccept: return "WAITING_FOR_ACCEPT";
        case State::Waiting:          return "WAITING";
        case State::InProgress:       return "IN_PROGRESS";
        case State::CartReachedGuest: return "CART_REACHED_GUEST";
        case State::Completed:        return "COMPLETED";
    }
    return "UNKNOWN";
}

const char* name(Event e)
{
    switch (e) {
        case Event::None:            return "NONE";
        case Event::AlertTimeout:    return "ALERT_TIMEOUT";
        case Event::Started:         return "STARTED";
        case Event::Loaded:          return "LOADED";
        case Event::Unloading:       return "UNLOADING";
        case Event::UnloadCancelled: return "UNLOAD_CANCELLED";
        case Event::Completed:       return "COMPLETED";
        case Event::Finished:        return "FINISHED";
    }
    return "?";
}

const char* name(AssignResult r)
{
    switch (r) {
        case AssignResult::Ok:       return "OK";
        case AssignResult::Busy:     return "BUSY";
        case AssignResult::NotReady: return "NOT_READY";
    }
    return "?";
}

} // namespace task

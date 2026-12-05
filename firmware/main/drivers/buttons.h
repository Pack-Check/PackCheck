/* =========================================================
 * Module  : buttons (driver)
 * Purpose : Reads the 5 physical buttons and turns them into
 *           clean events: Pressed, Released, Click, LongPress.
 * Inputs  : GPIO levels (active LOW, internal pull-ups)
 * Outputs : Event queue, read with buttons::next_event()
 * Notes   : - Debounced: a level must be stable 30 ms to count.
 *           - LongPress fires ONCE while still held (2 s), so the
 *             user gets feedback without having to let go.
 *           - Click fires on release only if LongPress did NOT.
 *           - The driver knows nothing about tasks or pages;
 *             the app decides what each event means.
 *           - Call update() every ~10 ms from the app task.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace buttons {

enum class Id : uint8_t {
    Accept,            // bellboy: accept request
    DisplayWake,       // wake display / home page
    WifiSetup,         // technician: Wi-Fi setup
    Calibration,       // technician: run calibration
    CalibrationPage,   // technician: hold 2 s to open calibration page
    Count
};

enum class Type : uint8_t {
    Pressed,     // went down (after debounce)
    Released,    // went up; held_ms = how long it was down
    Click,       // short press completed (released before long-press time)
    LongPress,   // held for LONG_PRESS_MS, fires once per press
};

struct Event {
    Id       id;
    Type     type;
    uint32_t held_ms;   // valid for Released / Click / LongPress
};

// Configure pins and create the event queue. Returns false on failure.
bool init();

// Sample all buttons; call every ~10 ms.
void update();

// Get the next event. Returns false if there is none.
bool next_event(Event& out);

// True while the button is (debounced) held down.
bool is_held(Id id);

// Direct pin read, no debounce. For start-up checks (before the
// app loop runs update()), e.g. "WIFI_SETUP held while powering on".
bool raw_down(Id id);

// Readable names for logs.
const char* name(Id id);
const char* name(Type type);

} // namespace buttons

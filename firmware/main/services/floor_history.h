/* =========================================================
 * Module  : floor_history (service)
 * Purpose : A small diary of floor detection, kept in flash, so
 *           a walk-around test (or a lift ride) can be read back
 *           later over USB with 'floor history':
 *             switches, blocked switches (and why), first fix,
 *             cart moving / stopped, BLE scan on / off.
 * Storage : last 48 events in RAM, saved to NVS at most every
 *           10 s (flash-friendly). Survives reboots, including
 *           the reset that opening the serial monitor causes.
 * Time    : no wall clock on the cart yet, so each event has the
 *           boot number and the time since that boot.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace floor_history {

enum class Type : uint8_t {
    Boot,          // floor restored at boot (to = floor, -1 unknown)
    First,         // first fix (no floor before)
    Switch,        // floor changed (from -> to)
    BlockParked,   // close beacon of 'to', but cart not moved in 2 min
    BlockMargin,   // close beacon of 'to', but not 6 dB above current ('extra' = current floor dBm)
    Moving,        // cart started moving
    Stopped,       // cart stopped
    ScanOn,        // BLE scanning resumed
    ScanOff,       // BLE scanning paused (parked)
};

struct Event {
    uint32_t up_s;     // seconds since that boot
    uint16_t boot;     // boot number
    Type     type;
    int8_t   from;     // floor before (-1 = unknown)
    int8_t   to;       // floor involved
    int8_t   rssi;     // dBm of the deciding beacon (0 = n/a)
    uint8_t  hits;     // packets in the window
    int8_t   extra;    // type-specific (see Type)
};

void init();                                    // after NVS; counts the boot
void add(Type t, int from = -1, int to = -1, int rssi = 0, int hits = 0, int extra = 0);
void update();                                  // app task: saves when due
int  list(Event* out, int max);                 // oldest first
void clear();
uint16_t boot_number();
const char* name(Type t);

constexpr int CAPACITY = 48;

} // namespace floor_history

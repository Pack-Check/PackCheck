/* =========================================================
 * Module  : ble_scan (service)
 * Purpose : Listens for BLE advertisements (passive scan: the
 *           cart never transmits) and keeps a small table of
 *           what it hears: per device the smoothed signal
 *           strength, when it was last heard and, for PackCheck
 *           beacons, the floor (see beacons.h).
 *           The floor DECISION is not made here: floor_detect
 *           reads this table.
 * Notes   : Scanning is switched on/off by floor_detect: on while
 *           the cart moves (or moved in the last 2 min) or the
 *           floor is unknown, off when parked (a parked cart
 *           cannot change floor). Console tools force it on.
 *           BLE shares the 2.4 GHz radio with Wi-Fi; ESP-IDF's
 *           coexistence scheduler splits the air time.
 * Threads : The NimBLE host task fills the table; snapshot()
 *           can be called from any task (mutex).
 * ========================================================= */
#pragma once

#include <cstdint>

namespace ble_scan {

enum class Kind : uint8_t {
    Other,        // not one of ours
    IBeacon,      // iBeacon with the PackCheck UUID (floor = Major)
    Registered,   // listed by MAC with 'beacon add'
};

struct Seen {
    uint8_t  mac[6];
    Kind     kind;
    int      floor;        // -1 if not ours
    char     name[17];     // advertised name, "" if none
    int      rssi;         // smoothed, dBm
    int      last_rssi;    // last packet, dBm
    uint32_t age_ms;       // since the last packet
    int      hits;         // packets in the requested window
    int      battery;      // % if the beacon sends it, else -1
};

bool start();              // after NVS + beacons::init()
bool running();            // scanning right now
void set_wanted(bool on);  // floor_detect: should we listen?
void force(bool on);       // console tools: listen regardless
void inhibit(bool on);     // OTA: radio for Wi-Fi only (beats wanted/forced)
uint32_t packets();        // advertisements received since boot

// Devices heard in the last 'max_age_ms', strongest first.
// 'hits' counts packets in the last 'window_ms'.
// ours_only: only PackCheck beacons (kind != Other).
int snapshot(Seen* out, int max, uint32_t max_age_ms, uint32_t window_ms, bool ours_only);

const char* name(Kind k);

} // namespace ble_scan

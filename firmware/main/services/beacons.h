/* =========================================================
 * Module  : beacons (service)
 * Purpose : Which BLE beacons belong to PackCheck, and on which
 *           floor each one is.
 *           Two kinds are accepted:
 *           1. iBeacon with the PackCheck UUID: floor = Major.
 *              (configurable beacons such as HoneyComm HCBB22,
 *               and the ESP32 test beacon). Nothing to register.
 *           2. Fixed beacons without iBeacon (IndieSemic
 *              ISC-Beacon-V01): identified by MAC address, floor
 *              taken from this list. Edited over USB:
 *                 beacon add <MAC> <floor> / beacon del / beacon list
 *           The list lives in NVS (namespace "beacons").
 * Threads : lookup() from the BLE host task; edits from the
 *           console task. All guarded by one mutex.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "logic/floor_rule.h"

namespace beacons {

// PackCheck iBeacon UUID (16 bytes, as sent over the air).
// Program every configurable beacon with:
//   EC67503A-6AF9-46E5-9375-3F487B740A7F
extern const uint8_t PACKCHECK_UUID[16];

constexpr int MAX_ENTRIES = 32;
constexpr int MAX_FLOOR   = logic::MAX_FLOOR;   // floors 0..127 (int8_t storage; basements: later)

struct Entry {
    uint8_t mac[6];                // as printed: mac[0] is the first byte "62:.."
    int8_t  floor;
};

bool init();                                   // load from NVS
int  lookup(const uint8_t mac[6]);             // floor, or -1 if not listed
bool add(const uint8_t mac[6], int floor);     // add or update; saves
bool remove(const uint8_t mac[6]);             // saves
int  list(Entry* out, int max);                // copy of the list, returns count

// "62:0A:09:19:A6:FD" <-> bytes
bool parse_mac(const char* s, uint8_t mac[6]);
void format_mac(const uint8_t mac[6], char out[18]);

} // namespace beacons

/* =========================================================
 * Module  : wifi (net)
 * Purpose : Keeps the cart on the hotel Wi-Fi, and runs the Wi-Fi
 *           setup hotspot when a technician asks for it.
 * Origin  : v1 NetworkManager.cpp (WiFiManager library).
 * Changes : - Reconnect starts IMMEDIATELY after a drop, then
 *             retries at 0.5 / 1 / 2 / 5 s (v1: waited 10 s, tried
 *             20 s, waited 10 s again -> slow after the lift).
 *           - Every (re)connect scans all channels and joins the
 *             STRONGEST access point of the hotel network (v1: only
 *             at boot, then stayed on a weak AP after changing floor).
 *           - Roaming while connected: if the signal falls below
 *             -75 dBm, a quick scan looks for an AP of the same
 *             network that is 10 dB better and moves to it.
 *           - 802.11k/v enabled: hotel APs that support it can steer
 *             the cart to a better AP themselves.
 *           - Setup like v1: hold WIFI_SETUP while powering on (the
 *             app task checks it and calls request_setup()). The phone
 *             joins the "PackCheck-xxxx" hotspot (password protected,
 *             v1 was open), a page opens, pick network, type password.
 *             The screen shows name + password. Ends by itself after
 *             5 min, or hold WIFI_SETUP 2 s to cancel.
 *           - Credentials in our own NVS namespace; the Wi-Fi driver
 *             is told not to write flash (WIFI_STORAGE_RAM).
 * Threads : init()/update() run in the NET task only. The other
 *           functions are safe from any task.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace wifi {

enum class Status : uint8_t {
    NoCredentials,   // never set up: hold WIFI_SETUP 2 s
    Connecting,      // trying / retrying
    Connected,       // has an IP address
    Setup,           // hotspot + setup page running
};

bool init();             // NET task: driver, saved network, start
void update();           // NET task: call every ~50 ms

Status status();
bool   connected();
bool   password_rejected();   // router refused the password 3 times in a row
int    rssi();           // dBm, 0 if not connected

void request_setup();    // start the setup hotspot (from app task)
void cancel_setup();     // stop it, back to normal

const char* setup_ap_name();      // "PackCheck-86FC"
const char* setup_ap_password();
const char* name(Status s);

} // namespace wifi

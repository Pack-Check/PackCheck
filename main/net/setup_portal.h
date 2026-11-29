/* =========================================================
 * Module  : setup_portal (net)
 * Purpose : The phone page of the Wi-Fi setup hotspot.
 *           - small web server on http://192.168.4.1
 *           - "captive portal": a tiny DNS server answers every
 *             name with 192.168.4.1, so the phone opens the page by
 *             itself after joining the hotspot (like v1 WiFiManager)
 *           - the page lists nearby networks + a field for a hidden
 *             one, and a password field
 * Notes   : Started/stopped by the wifi module (NET task). The
 *           result is collected with take_saved().
 * ========================================================= */
#pragma once

#include <cstddef>
#include <cstdint>

namespace portal {

constexpr int MAX_NETWORKS = 15;

struct Network {
    char ssid[33];
    int8_t rssi;
    bool secure;
};

bool start(const char* cart_name, const Network* list, int count);
void stop();

// True once (per save) when the user submitted a valid network.
bool take_saved(char* ssid, size_t ssid_len, char* pass, size_t pass_len);

} // namespace portal

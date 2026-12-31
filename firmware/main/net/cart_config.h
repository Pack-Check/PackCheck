/* =========================================================
 * Module  : cart_config (net)
 * Purpose : Who this cart is and which broker it talks to,
 *           entered once over USB ("provision" command) and kept
 *           in flash (NVS namespace "cart"). Same firmware file
 *           for every cart; survives firmware/OTA updates.
 * Origin  : v1 had CART_ID and the broker hard-coded in Config.h
 *           and the MQTT login in NVS via a 5 s serial wait at
 *           every boot.
 * Threads : get() returns a copy, safe from any task. Writers:
 *           console task only.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace cart_config {

struct Config {
    char     hotel_id[24];    // positive hotel ID, required for per-cart MQTT identity
    char     cart_id[32];     // letters, digits, - and _ (used in topics)
    char     host[128];       // broker hostname
    uint16_t port;            // 8883 = MQTT over TLS
    char     user[64];
    char     pass[64];
};

constexpr uint16_t DEFAULT_PORT = 8883;

bool     init();                    // load from flash
bool     provisioned();             // cart id + host present; MQTT startup validates identity and credentials
Config   get();                     // copy
bool     save(const Config& c);     // validate + write + bump generation
// Rotate only MQTT credentials in NVS without overwriting hotel_id, cart_id,
// broker host/port, Wi-Fi, calibration, or beacon config.
bool     rotate_credentials(const char* user, const char* pass);
bool     clear();
uint32_t generation();              // changes on every save/rotate/clear

// Validation helpers (also used by the console while typing)
bool valid_hotel_id(const char* s);
bool valid_cart_id(const char* s);
bool valid_host(const char* s);
bool valid_mqtt_username(const char* hotel_id, const char* cart_id, const char* user);
bool valid_mqtt_password(const char* pass);

} // namespace cart_config

/* =========================================================
 * Module  : mqtt_topics (logic)
 * Purpose : Pure validation and topic formatting for PackCheck
 *           hotel-scoped MQTT cart topics (with legacy fallback
 *           when hotel_id has not yet been provisioned in NVS).
 * Notes   : Header-only C++17 with no ESP-IDF dependencies so
 *           host unit tests can test the exact firmware rules.
 * ========================================================= */
#pragma once

#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace logic {

constexpr size_t HOTEL_ID_MAX_LEN  = 19;  // signed 64-bit positive integer digits
constexpr size_t HOTEL_ID_SIZE     = 24;
constexpr size_t CART_ID_MAX_LEN   = 31;
constexpr size_t CART_ID_SIZE      = 32;
constexpr size_t MQTT_TOPIC_SIZE   = 128;
constexpr size_t MQTT_CLIENT_SIZE  = 64;
constexpr size_t MQTT_USER_SIZE    = 64;
constexpr size_t MQTT_PASS_MIN_LEN = 12;

inline bool valid_hotel_id(const char* s)
{
    if (!s || !s[0]) return false;
    size_t n = strlen(s);
    if (n > HOTEL_ID_MAX_LEN) return false;
    if (s[0] < '1' || s[0] > '9') return false;
    for (size_t i = 1; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

inline bool valid_cart_id(const char* s)
{
    if (!s) return false;
    size_t n = strlen(s);
    if (n == 0 || n > CART_ID_MAX_LEN) return false;
    for (; *s; s++) {
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_') return false;
    }
    return true;
}

inline bool build_cart_topic(char* out, size_t out_len,
                             const char* hotel_id,
                             const char* cart_id,
                             const char* suffix)
{
    if (!out || out_len == 0) return false;
    out[0] = '\0';

    if (!valid_cart_id(cart_id) || !suffix || !suffix[0]) return false;
    for (const char* p = suffix; *p; p++) {
        if (isspace((unsigned char)*p) || *p == '+' || *p == '#') return false;
    }

    int written;
    if (hotel_id && hotel_id[0]) {
        if (!valid_hotel_id(hotel_id)) return false;
        written = snprintf(out, out_len, "packcheck/v1/hotel/%s/cart/%s/%s",
                           hotel_id, cart_id, suffix);
    } else {
        // Backward compatibility for OTA-updated devices not yet provisioned with hotel_id.
        written = snprintf(out, out_len, "packcheck/v1/cart/%s/%s",
                           cart_id, suffix);
    }

    if (written < 0 || (size_t)written >= out_len) {
        out[0] = '\0';
        return false;
    }
    return true;
}

inline bool build_mqtt_client_id(char* out, size_t out_len,
                                 const char* hotel_id,
                                 const char* cart_id)
{
    if (!out || out_len == 0) return false;
    out[0] = '\0';

    if (!valid_cart_id(cart_id)) return false;

    int written;
    if (hotel_id && hotel_id[0]) {
        if (!valid_hotel_id(hotel_id)) return false;
        written = snprintf(out, out_len, "h%s-%s", hotel_id, cart_id);
    } else {
        written = snprintf(out, out_len, "%s", cart_id);
    }

    if (written < 0 || (size_t)written >= out_len) {
        out[0] = '\0';
        return false;
    }
    return true;
}

inline bool build_mqtt_username(char* out, size_t out_len,
                                const char* hotel_id,
                                const char* cart_id)
{
    if (!out || out_len == 0) return false;
    out[0] = '\0';

    if (!valid_hotel_id(hotel_id) || !valid_cart_id(cart_id)) return false;

    int written = snprintf(out, out_len, "cart-h%s-%s", hotel_id, cart_id);
    if (written < 0 || (size_t)written >= out_len) {
        out[0] = '\0';
        return false;
    }
    return true;
}

inline bool is_valid_cart_username(const char* username,
                                   const char* hotel_id,
                                   const char* cart_id)
{
    if (!username || !username[0]) return false;
    char expected[MQTT_USER_SIZE];
    if (!build_mqtt_username(expected, sizeof expected, hotel_id, cart_id)) {
        return false;
    }
    return strcmp(username, expected) == 0;
}

inline bool is_valid_cart_password(const char* password)
{
    if (!password) return false;
    size_t n = strlen(password);
    if (n < MQTT_PASS_MIN_LEN) return false;
    for (size_t i = 0; i < n; i++) {
        if (!isspace((unsigned char)password[i])) return true;
    }
    return false;
}

} // namespace logic

/* =========================================================
 * Module  : console (net)
 * Purpose : See console.h.
 * ========================================================= */
#include "net/console.h"
#include "net/cart_config.h"
#include "net/mqtt_link.h"
#include "net/wifi.h"
#include "net/ota.h"
#include "core/app_task.h"
#include "core/power.h"
#include "core/system_info.h"
#include "logic/mqtt_topics.h"
#include "drivers/buzzer.h"
#include "services/beacons.h"
#include "services/ble_scan.h"
#include "services/floor_detect.h"
#include "services/floor_history.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_log.h"

static const char* TAG = "console";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr uart_port_t PORT          = (uart_port_t)CONFIG_ESP_CONSOLE_UART_NUM;
constexpr uint32_t    FIELD_TIMEOUT = 120000;     // abort a question after 2 min
constexpr uint32_t    STACK_BYTES   = 6144;     // floor watch + BLE snapshot
constexpr UBaseType_t PRIORITY      = 2;
constexpr uint32_t    TYPING_IDLE   = 30000;      // typed but no Enter: resume logs after 30 s

// Logs are paused while someone types, so lines don't mix with the input.
bool s_muted = false;
void mute(bool on)
{
    if (on == s_muted) return;
    s_muted = on;
    esp_log_level_set("*", on ? ESP_LOG_ERROR : ESP_LOG_INFO);
}

// ---------------------------------------------------------
// SECTION: Line input (echo, backspace, password stars)
// ---------------------------------------------------------
// Returns the length, or -1 on timeout / Ctrl+C.
int read_line(char* buf, size_t len, bool secret, uint32_t timeout_ms)
{
    size_t n = 0;
    uint32_t idle = 0;
    static char last = 0;
    for (;;) {
        uint8_t c;
        if (uart_read_bytes(PORT, &c, 1, pdMS_TO_TICKS(100)) <= 0) {
            idle += 100;
            if (!timeout_ms && n && idle == TYPING_IDLE) mute(false);   // abandoned line
            if (timeout_ms && idle >= timeout_ms) { printf("\n(timeout)\n"); return -1; }
            continue;
        }
        idle = 0;
        char prev = last;
        last = (char)c;
        if (c == '\n' && prev == '\r') continue;            // CR LF = one Enter
        if (c == '\r' || c == '\n') { buf[n] = 0; printf("\n"); fflush(stdout); return (int)n; }
        if (c == 3) { printf("^C\n"); return -1; }           // Ctrl+C
        if (c == 8 || c == 127) {                            // backspace
            if (n) { n--; printf("\b \b"); fflush(stdout); }
            continue;
        }
        if (c < 32 || c > 126) continue;
        if (n + 1 < len) {
            mute(true);                                      // typing: pause logs
            buf[n++] = (char)c;
            putchar(secret ? '*' : (char)c);
            fflush(stdout);
        }
    }
}

// Ask one field. Enter keeps 'current'. false = aborted.
bool ask(const char* label, const char* current, char* out, size_t len,
         bool secret, bool (*valid)(const char*))
{
    for (;;) {
        if (secret) printf("%s [%s]: ", label, current[0] ? "set, Enter keeps it" : "empty");
        else        printf("%s [%s]: ", label, current[0] ? current : "none");
        fflush(stdout);
        char in[128];
        int n = read_line(in, sizeof in, secret, FIELD_TIMEOUT);
        if (n < 0) return false;
        const char* v = n ? in : current;
        if (strlen(v) >= len) { printf("  too long (max %u)\n", unsigned(len - 1)); continue; }
        if (valid && !valid(v)) { printf("  not valid, try again\n"); continue; }
        snprintf(out, len, "%s", v);
        return true;
    }
}

bool any(const char*) { return true; }

// ---------------------------------------------------------
// SECTION: Commands
// ---------------------------------------------------------
void cmd_help()
{
    printf("\nCommands:\n"
           "  show                     hotel/cart ID, broker, firmware, Wi-Fi, MQTT, floor\n"
           "  provision                set hotel ID, cart ID, broker host/port, MQTT login\n"
           "  mqtt-rotate              rotate only MQTT password/username (keeps other settings)\n"
           "  clear                    erase the provisioning\n"
           "  beacon scan              list BLE devices heard for 10 s (copy MACs)\n"
           "  beacon list              beacons registered by MAC\n"
           "  beacon add <MAC> <floor> register a fixed beacon (e.g. IndieSemic)\n"
           "  beacon del <MAC>         remove it\n"
           "  floor watch              live signal per floor (any key stops)\n"
           "  floor survey             repeat: 5 s to move the tag, 10 s measure, summary\n"
           "  floor history [clear]    what floor detection did (kept across reboots)\n"
           "  ota <version> <url>      firmware update (team only; signed release link)\n"
           "  floor threshold [dBm]    show / set the 'close' level (default -65)\n"
           "  power [stay|auto]        power mode; 'stay' keeps the CPU awake (testing)\n"
           "  (when the cart is IDLE the CPU sleeps: press Enter once, then type)\n\n");
}

void cmd_show()
{
    cart_config::Config c = cart_config::get();
    printf("\n--- PackCheck ---\n");
    printf("  Firmware : %s\n", esp_app_get_description()->version);
    printf("  Hotel ID : %s\n", c.hotel_id[0] ? c.hotel_id : "(not set - MQTT disabled)");
    printf("  Cart ID  : %s\n", c.cart_id[0] ? c.cart_id : "(not set)");
    char client_id[logic::MQTT_CLIENT_SIZE] = "(not set)";
    if (c.cart_id[0]) {
        logic::build_mqtt_client_id(client_id, sizeof client_id, c.hotel_id, c.cart_id);
    }
    printf("  Broker   : %s:%u\n", c.host[0] ? c.host : "(not set)", c.port);
    printf("  ClientID : %s\n", client_id);
    printf("  Username : %s\n", c.user[0] ? c.user : "(not set)");
    printf("  Password : %s\n", c.pass[0] ? "(set)" : "(not set)");
    printf("  Wi-Fi    : %s", wifi::name(wifi::status()));
    if (wifi::connected()) printf(" (%d dBm)", wifi::rssi());
    mqtt_link::Stats ms = mqtt_link::stats();
    printf("\n  MQTT     : %s (c=%lu d=%lu q=%lu ef=%lu dr=%lu)\n",
           mqtt_link::name(mqtt_link::state()),
           (unsigned long)ms.connects,
           (unsigned long)ms.disconnects,
           (unsigned long)ms.queued,
           (unsigned long)ms.enqueue_failures,
           (unsigned long)ms.dropped_oldest);
    printf("  Reset    : %s | RAM %u KB (min %u, max %u) | PSRAM %u KB\n",
           system_info::reset_reason_text(),
           (unsigned)(system_info::free_internal_ram() / 1024),
           (unsigned)(system_info::min_free_internal_ram() / 1024),
           (unsigned)(system_info::largest_free_internal_ram() / 1024),
           (unsigned)(system_info::free_psram() / 1024));
    int f = floor_detect::current();
    if (f >= 0) printf("  Floor    : %d", f); else printf("  Floor    : unknown");
    printf(" (threshold %d dBm)\n", floor_detect::threshold());
    if (ota::state() != ota::State::Idle)
    {
        if (ota::retry_in_s())
            printf("  Update   : %s %s (retry %d/3 in %lu s)\n", ota::name(ota::state()), ota::target(),
                   ota::retries(), (unsigned long)ota::retry_in_s());
        else
            printf("  Update   : %s %s\n", ota::name(ota::state()), ota::target());
    }
    printf("  Power    : %s%s\n", app_task::power_mode(),
           power::supported() ? "" : " - power management off in this build");
    printf("  BLE      : %s, %lu packets heard\n\n",
           ble_scan::running() ? "scanning" : "paused (cart parked: floor cannot change)",
           (unsigned long)ble_scan::packets());
}

// ---------------------------------------------------------
// SECTION: BLE / floor commands
// ---------------------------------------------------------
// Waits up to ms; true if a key was pressed (it is consumed)
bool key_pressed(uint32_t ms)
{
    uint8_t c;
    return uart_read_bytes(PORT, &c, 1, pdMS_TO_TICKS(ms)) > 0;
}

void cmd_beacon_scan()
{
    constexpr int MAX = 16;
    static ble_scan::Seen s[MAX];
    printf("\nListening for 10 s (hold the beacon close to the cart)...\n");
    fflush(stdout);
    for (int i = 0; i < 10; i++) {
        if (key_pressed(1000)) break;
        putchar('.');
        fflush(stdout);
    }
    int n = ble_scan::snapshot(s, MAX, 10000, 10000, false);
    printf("\n\n  %-17s  %5s  %4s  %-9s %-5s  %s\n", "MAC", "dBm", "pkts", "PackCheck", "floor", "name");
    for (int i = 0; i < n; i++) {
        char mac[18];
        beacons::format_mac(s[i].mac, mac);
        char fl[12] = "-";
        if (s[i].floor >= 0) snprintf(fl, sizeof fl, "%d", s[i].floor);
        printf("  %s  %5d  %4d  %-9s %-5s  %s", mac, s[i].rssi, s[i].hits,
               ble_scan::name(s[i].kind), fl, s[i].name);
        if (s[i].battery >= 0) printf("  (battery %d%%)", s[i].battery);
        printf("\n");
    }
    if (!n) printf("  (nothing heard: is BLE scanning? see 'show')\n");
    printf("\nStrongest first. Register a fixed beacon with:  beacon add <MAC> <floor>\n\n");
}

void cmd_beacon_list()
{
    beacons::Entry e[beacons::MAX_ENTRIES];
    int n = beacons::list(e, beacons::MAX_ENTRIES);
    printf("\n%d beacon(s) registered by MAC:\n", n);
    for (int i = 0; i < n; i++) {
        char mac[18];
        beacons::format_mac(e[i].mac, mac);
        printf("  %s  floor %d\n", mac, e[i].floor);
    }
    printf("iBeacons with the PackCheck UUID need no registration (floor = Major).\n\n");
}

void cmd_beacon_add(const char* mac_s, const char* floor_s)
{
    uint8_t mac[6];
    char* end = nullptr;
    long f = floor_s ? strtol(floor_s, &end, 10) : -1;
    if (!mac_s || !beacons::parse_mac(mac_s, mac)) { printf("MAC must look like 62:0A:09:19:A6:FD\n"); return; }
    if (!floor_s || *end || f < 0 || f > beacons::MAX_FLOOR) {
        printf("Floor must be 0..%d\n", beacons::MAX_FLOOR);
        return;
    }
    char m[18];
    beacons::format_mac(mac, m);
    if (beacons::add(mac, (int)f)) printf("Saved: %s = floor %ld\n", m, f);
    else                           printf("Not saved (list full or flash error)\n");
}

void cmd_beacon_del(const char* mac_s)
{
    uint8_t mac[6];
    if (!mac_s || !beacons::parse_mac(mac_s, mac)) { printf("MAC must look like 62:0A:09:19:A6:FD\n"); return; }
    printf(beacons::remove(mac) ? "Removed\n" : "Not in the list\n");
}

void cmd_floor_watch()
{
    printf("\nLive floor signals, once a second. Press any key to stop.\n");
    printf("A floor can be chosen when its signal >= %d dBm with >= %d packets in 6 s.\n\n",
           floor_detect::threshold(), floor_detect::MIN_HITS);
    floor_detect::FloorView v[12];
    do {
        int n = floor_detect::view(v, 12);
        int cur = floor_detect::current();
        if (cur >= 0) printf("floor %d | ", cur); else printf("floor ? | ");
        printf("moved<2min %s | ", floor_detect::moved_recently() ? "yes" : "no ");
        if (!n) printf("no PackCheck beacon heard");
        for (int i = 0; i < n; i++) {
            bool close = v[i].rssi >= floor_detect::threshold() && v[i].hits >= floor_detect::MIN_HITS;
            printf("F%d %d dBm (%d)%s  ", v[i].floor, v[i].rssi, v[i].hits, close ? "*" : "");
        }
        printf("\n");
        fflush(stdout);
    } while (!key_pressed(1000));
    printf("Stopped. (* = close enough to switch to)\n\n");
}

// Hands-free distance test: move the tag during the 5 s pause,
// keep still during the 10 s measurement, read the summary line.
void cmd_floor_survey()
{
    constexpr uint32_t MOVE_MS = 5000, MEASURE_MS = 10000, SAMPLE_MS = 250;
    constexpr int MAXF = 8;
    printf("\nFLOOR SURVEY. Each step: 5 s to move the tag (beep), 10 s measuring (beep), summary.\n"
           "Keep the tag still while measuring. Any key stops.\n"
           "'CLOSE' = average >= %d dBm AND >= %d packets per 6 s (same test as the real rule).\n\n",
           floor_detect::threshold(), floor_detect::MIN_HITS);
    for (int step = 1;; step++) {
        printf("Step %d: move the tag now...", step);
        fflush(stdout);
        if (key_pressed(MOVE_MS)) break;
        buzzer::play(buzzer::Pattern::Confirm);
        printf(" measuring...");
        fflush(stdout);

        struct Acc { int floor; long sum; int n, min, max, hits; } acc[MAXF] = {};
        int nf = 0;
        bool stop = false;
        for (uint32_t t = 0; t < MEASURE_MS; t += SAMPLE_MS) {
            floor_detect::FloorView v[MAXF];
            int n = floor_detect::view(v, MAXF);
            for (int i = 0; i < n; i++) {
                int k = 0;
                while (k < nf && acc[k].floor != v[i].floor) k++;
                if (k == nf) {
                    if (nf == MAXF) continue;
                    acc[nf++] = { v[i].floor, 0, 0, 0, -200, 0 };
                }
                Acc& a = acc[k];
                a.sum += v[i].rssi;
                if (a.n == 0 || v[i].rssi < a.min) a.min = v[i].rssi;
                if (v[i].rssi > a.max) a.max = v[i].rssi;
                a.hits += v[i].hits;
                a.n++;
            }
            if (key_pressed(SAMPLE_MS)) { stop = true; break; }
        }
        buzzer::play(buzzer::Pattern::Confirm);
        printf(" done\n  -> ");
        if (!nf) printf("no PackCheck beacon heard");
        for (int k = 0; k < nf; k++) {
            const Acc& a = acc[k];
            int avg = (int)(a.sum / a.n);
            float hits = a.hits / (float)a.n;               // avg packets per 6 s window
            float pps = hits * 1000.0f / floor_detect::WINDOW_MS;
            bool strong = avg >= floor_detect::threshold();
            bool enough = hits >= floor_detect::MIN_HITS;
            printf("F%d avg %d dBm (min %d, max %d), %.1f pkt/s, %s   ", a.floor, avg, a.min, a.max, pps,
                   strong && enough ? "CLOSE" : !strong ? "not close (weak)" : "not close (too few packets)");
        }
        printf("\n");
        fflush(stdout);
        if (stop) break;
    }
    printf("Survey stopped.\n\n");
}

void cmd_floor_history(bool clear)
{
    if (clear) { floor_history::clear(); printf("Floor history cleared\n"); return; }
    static floor_history::Event ev[floor_history::CAPACITY];
    int n = floor_history::list(ev, floor_history::CAPACITY);
    printf("\nFloor history (oldest first, %d events). Now: boot #%u\n", n,
           (unsigned)floor_history::boot_number());
    printf("  boot  time      event\n");
    for (int i = 0; i < n; i++) {
        const auto& e = ev[i];
        unsigned s = e.up_s;
        printf("  #%-4u %02u:%02u:%02u  ", (unsigned)e.boot, s / 3600, (s / 60) % 60, s % 60);
        using T = floor_history::Type;
        switch (e.type) {
            case T::Boot:
                if (e.to >= 0) printf("BOOT, floor %d restored\n", e.to); else printf("BOOT, floor unknown\n");
                break;
            case T::First:
                printf("FIRST FIX floor %d (%d dBm, %u pkts)\n", e.to, e.rssi, e.hits);
                break;
            case T::Switch:
                printf("SWITCH floor %d -> %d (%d dBm, %u pkts)\n", e.from, e.to, e.rssi, e.hits);
                break;
            case T::BlockParked:
                printf("BLOCKED floor %d (%d dBm, %u pkts): cart not moved in 2 min\n", e.to, e.rssi, e.hits);
                break;
            case T::BlockMargin:
                printf("BLOCKED floor %d (%d dBm): floor %d still %d dBm, needs 6 dB more\n",
                       e.to, e.rssi, e.from, e.extra);
                break;
            default:
                printf("%s\n", floor_history::name(e.type));
                break;
        }
    }
    printf("Times are since that boot. 'floor history clear' empties it.\n\n");
}

void cmd_floor_threshold(const char* v)
{
    if (!v) { printf("Threshold: %d dBm\n", floor_detect::threshold()); return; }
    char* end;
    long d = strtol(v, &end, 10);
    if (*end || !floor_detect::set_threshold((int)d)) printf("Give a value from -100 to -30 (dBm)\n");
    else printf("Threshold: %ld dBm (saved)\n", d);
}

bool valid_port(const char* s)
{
    char* end;
    long p = strtol(s, &end, 10);
    return *s && !*end && p > 0 && p < 65536;
}

void cmd_provision()
{
    mute(true);
    cart_config::Config cur = cart_config::get();
    cart_config::Config c = cur;
    printf("\n=== PROVISION (Enter = keep current, Ctrl+C = cancel) ===\n");

    char cur_port[8], port[8];
    snprintf(cur_port, sizeof cur_port, "%u", cur.port ? cur.port : cart_config::DEFAULT_PORT);
    bool ok = ask("Hotel ID (numeric ID > 0)", cur.hotel_id, c.hotel_id, sizeof c.hotel_id,
                  false, cart_config::valid_hotel_id)
           && ask("Cart ID (letters, digits, - _)", cur.cart_id, c.cart_id, sizeof c.cart_id,
                  false, cart_config::valid_cart_id)
           && ask("Broker host", cur.host, c.host, sizeof c.host, false, cart_config::valid_host)
           && ask("Broker port", cur_port, port, sizeof port, false, valid_port);
    if (ok) {
        char expected_user[logic::MQTT_USER_SIZE] = "";
        logic::build_mqtt_username(expected_user, sizeof expected_user, c.hotel_id, c.cart_id);
        printf("Expected unique MQTT username: %s\n", expected_user);
        const char* default_user = cart_config::valid_mqtt_username(c.hotel_id, c.cart_id, cur.user)
                                 ? cur.user : expected_user;
        for (;;) {
            if (!ask("MQTT username", default_user, c.user, sizeof c.user, false, any)) { ok = false; break; }
            if (cart_config::valid_mqtt_username(c.hotel_id, c.cart_id, c.user)) break;
            printf("  must match %s (no shared credentials)\n", expected_user);
        }
    }
    if (ok) {
        const char* current_password =
                strcmp(cur.hotel_id, c.hotel_id) == 0
                        && strcmp(cur.cart_id, c.cart_id) == 0
                        && cart_config::valid_mqtt_username(cur.hotel_id, cur.cart_id, cur.user)
                ? cur.pass
                : "";
        ok = ask("MQTT password (min 12 chars)", current_password, c.pass, sizeof c.pass,
                 true, cart_config::valid_mqtt_password);
    }
    if (!ok) { printf("Cancelled, nothing changed.\n"); mute(false); return; }
    c.port = (uint16_t)atoi(port);

    printf("\n  Hotel ID : %s\n  Cart ID  : %s\n  Broker   : %s:%u\n  Username : %s\n  Password : %s\n",
           c.hotel_id, c.cart_id, c.host, c.port, c.user, c.pass[0] ? "(set)" : "(empty)");
    printf("Save? (yes/no): ");
    fflush(stdout);
    char yn[8];
    if (read_line(yn, sizeof yn, false, FIELD_TIMEOUT) < 0 || strcmp(yn, "yes") != 0) {
        printf("Not saved.\n");
        mute(false);
        return;
    }
    if (cart_config::save(c)) printf("Saved. Connecting to the broker...\n\n");
    else                      printf("SAVE FAILED (see log).\n\n");
    mute(false);
    ESP_LOGI(TAG, "Provisioning updated: hotel %s, cart \"%s\"", c.hotel_id, c.cart_id);
}

void cmd_mqtt_rotate()
{
    mute(true);
    cart_config::Config cur = cart_config::get();
    if (!cur.cart_id[0]) {
        printf("Cart is not provisioned yet. Run 'provision' first.\n\n");
        mute(false);
        return;
    }
    char expected_user[logic::MQTT_USER_SIZE] = "";
    if (!cart_config::valid_hotel_id(cur.hotel_id)) {
        printf("Hotel ID is required for a unique MQTT identity. Run 'provision' first.\n\n");
        mute(false);
        return;
    }
    logic::build_mqtt_username(expected_user, sizeof expected_user, cur.hotel_id, cur.cart_id);
    printf("\n=== ROTATE MQTT CREDENTIALS (keeps hotel, cart, broker, Wi-Fi, calibration) ===\n");
    printf("  Identity : %s (fixed for hotel %s / cart %s)\n",
           expected_user, cur.hotel_id, cur.cart_id);
    char new_user[sizeof cur.user] = "";
    char new_pass[sizeof cur.pass] = "";
    snprintf(new_user, sizeof new_user, "%s", expected_user);
    if (!ask("New MQTT password (min 12 chars)", "", new_pass, sizeof new_pass,
             true, cart_config::valid_mqtt_password)) {
        printf("Cancelled, nothing changed.\n");
        mute(false);
        return;
    }
    printf("Apply rotated credentials? (yes/no): ");
    fflush(stdout);
    char yn[8];
    if (read_line(yn, sizeof yn, false, FIELD_TIMEOUT) < 0 || strcmp(yn, "yes") != 0) {
        printf("Not changed.\n");
        mute(false);
        return;
    }
    if (cart_config::rotate_credentials(new_user, new_pass)) {
        printf("Rotated. Reconnecting with new credentials...\n\n");
    } else {
        printf("ROTATION FAILED (see log).\n\n");
    }
    mute(false);
}

void cmd_clear()
{
    mute(true);
    printf("\nErase cart ID, broker and MQTT login? Type yes: ");
    fflush(stdout);
    char yn[8];
    bool yes = read_line(yn, sizeof yn, false, FIELD_TIMEOUT) >= 0 && strcmp(yn, "yes") == 0;
    if (yes && cart_config::clear()) printf("Erased. The cart is not provisioned now.\n\n");
    else                             printf("Nothing changed.\n\n");
    mute(false);
}

void console_task(void*)
{
    char line[300];                     // long enough for an OTA release link
    for (;;) {
        if (read_line(line, sizeof line, false, 0) <= 0) { mute(false); continue; }
        // Ignore spaces before/after the command ("show " = "show")
        char* cmd = line;
        while (*cmd == ' ') cmd++;
        for (size_t n = strlen(cmd); n && cmd[n - 1] == ' '; n--) cmd[n - 1] = 0;
        if (!*cmd) { mute(false); continue; }
        // Split into words: "beacon add 62:.. 3" -> w[0..3]
        char copy[300];
        snprintf(copy, sizeof copy, "%s", cmd);
        const char* w[4] = {};
        int nw = 0;
        for (char* t = strtok(copy, " "); t && nw < 4; t = strtok(nullptr, " ")) w[nw++] = t;
        auto is = [&](int i, const char* s) { return i < nw && strcmp(w[i], s) == 0; };

        if      (is(0, "help") && nw == 1)      cmd_help();
        else if (is(0, "show") && nw == 1)      cmd_show();
        else if (is(0, "provision") && nw == 1) cmd_provision();
        else if (is(0, "mqtt-rotate") && nw == 1) cmd_mqtt_rotate();
        else if (is(0, "clear") && nw == 1)     cmd_clear();
        else if (is(0, "beacon") && is(1, "scan"))  { mute(true); ble_scan::force(true); cmd_beacon_scan(); ble_scan::force(false); }
        else if (is(0, "beacon") && is(1, "list"))  cmd_beacon_list();
        else if (is(0, "beacon") && is(1, "add"))   cmd_beacon_add(w[2], w[3]);
        else if (is(0, "beacon") && is(1, "del"))   cmd_beacon_del(w[2]);
        else if (is(0, "floor") && is(1, "watch"))  { mute(true); ble_scan::force(true); cmd_floor_watch(); ble_scan::force(false); }
        else if (is(0, "floor") && is(1, "survey")) { mute(true); ble_scan::force(true); cmd_floor_survey(); ble_scan::force(false); }
        else if (is(0, "floor") && is(1, "history")) cmd_floor_history(is(2, "clear"));
        else if (is(0, "power") && nw == 1) printf("Power: %s\n", app_task::power_mode());
        else if (is(0, "power") && is(1, "stay")) power::set_stay_awake(true);
        else if (is(0, "power") && is(1, "auto")) power::set_stay_awake(false);
        else if (is(0, "ota") && nw == 1) printf("Usage: ota <version> <url>\n");
        else if (is(0, "ota") && nw == 3) {
            char why[80];
            bool ok = ota::request(w[1], w[2], why, sizeof why);
            printf(ok ? "Update %s: %s\n" : "Update %s refused: %s\n", w[1], why);
        }
        else if (is(0, "floor") && is(1, "threshold")) cmd_floor_threshold(w[2]);
        else printf("Unknown command \"%s\" (type help)\n", cmd);
        mute(false);                                         // logs resume
    }
}

} // namespace

namespace console {

bool start()
{
    if (!uart_is_driver_installed(PORT) &&
        uart_driver_install(PORT, 512, 0, 0, nullptr, 0) != ESP_OK) {
        ESP_LOGE(TAG, "Serial input not available");
        return false;
    }
    if (xTaskCreatePinnedToCore(console_task, "console", STACK_BYTES, nullptr,
                                PRIORITY, nullptr, 0) != pdPASS) {
        return false;
    }
    ESP_LOGI(TAG, "Serial commands ready (type help)");
    return true;
}

} // namespace console

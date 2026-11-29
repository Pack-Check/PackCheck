/* =========================================================
 * Module  : console (net)
 * Purpose : See console.h.
 * ========================================================= */
#include "net/console.h"
#include "net/cart_config.h"
#include "net/mqtt_link.h"
#include "net/wifi.h"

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
constexpr uint32_t    STACK_BYTES   = 4096;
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
           "  show       cart ID, broker, login, firmware, Wi-Fi, MQTT\n"
           "  provision  set cart ID, broker host/port, MQTT login\n"
           "  clear      erase the provisioning\n\n");
}

void cmd_show()
{
    cart_config::Config c = cart_config::get();
    printf("\n--- PackCheck ---\n");
    printf("  Firmware : %s\n", esp_app_get_description()->version);
    printf("  Cart ID  : %s\n", c.cart_id[0] ? c.cart_id : "(not set)");
    printf("  Broker   : %s:%u\n", c.host[0] ? c.host : "(not set)", c.port);
    printf("  Username : %s\n", c.user[0] ? c.user : "(not set)");
    printf("  Password : %s\n", c.pass[0] ? "(set)" : "(not set)");
    printf("  Wi-Fi    : %s", wifi::name(wifi::status()));
    if (wifi::connected()) printf(" (%d dBm)", wifi::rssi());
    printf("\n  MQTT     : %s\n\n", mqtt_link::name(mqtt_link::state()));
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
    bool ok = ask("Cart ID (letters, digits, - _)", cur.cart_id, c.cart_id, sizeof c.cart_id,
                  false, cart_config::valid_cart_id)
           && ask("Broker host", cur.host, c.host, sizeof c.host, false, cart_config::valid_host)
           && ask("Broker port", cur_port, port, sizeof port, false, valid_port)
           && ask("MQTT username", cur.user, c.user, sizeof c.user, false, any)
           && ask("MQTT password", cur.pass, c.pass, sizeof c.pass, true, any);
    if (!ok) { printf("Cancelled, nothing changed.\n"); mute(false); return; }
    c.port = (uint16_t)atoi(port);

    printf("\n  Cart ID  : %s\n  Broker   : %s:%u\n  Username : %s\n  Password : %s\n",
           c.cart_id, c.host, c.port, c.user, c.pass[0] ? "(set)" : "(empty)");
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
    ESP_LOGI(TAG, "Provisioning updated: cart \"%s\"", c.cart_id);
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
    char line[64];
    for (;;) {
        if (read_line(line, sizeof line, false, 0) <= 0) { mute(false); continue; }
        // Ignore spaces before/after the command ("show " = "show")
        char* cmd = line;
        while (*cmd == ' ') cmd++;
        for (size_t n = strlen(cmd); n && cmd[n - 1] == ' '; n--) cmd[n - 1] = 0;
        if (!*cmd) { mute(false); continue; }
        if      (strcmp(cmd, "help") == 0)      cmd_help();
        else if (strcmp(cmd, "show") == 0)      cmd_show();
        else if (strcmp(cmd, "provision") == 0) cmd_provision();
        else if (strcmp(cmd, "clear") == 0)     cmd_clear();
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

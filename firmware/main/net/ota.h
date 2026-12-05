/* =========================================================
 * Module  : ota (net)
 * Purpose : Firmware updates over Wi-Fi, started only by the
 *           team (MQTT topic .../ota, or 'ota' over USB).
 * Safety  : 1. Link must start with ota_config::URL_PREFIX.
 *           2. Image must be signed with the team's private key
 *              (checked by ESP-IDF before it is accepted; an
 *              unsigned or wrongly signed image is refused).
 *           3. Starts only when the cart is idle: no task,
 *              parked, not calibrating, Wi-Fi up. Once started,
 *              moving the cart does NOT stop it.
 *           4. New firmware must reach MQTT within 10 minutes,
 *              otherwise the cart restarts and the bootloader
 *              goes back to the previous firmware (rollback).
 * During  : new tasks are refused with "UPDATING"; BLE scan
 *           paused; screen shows "Updating" when woken (button
 *           or movement, 15 s).
 * Network : IPv4 only. No answer / dropped download -> retried
 *           3 times (after 30 s, 2 min, 5 min; the cart is usable
 *           in between), then FAILED. A wrong signature, wrong
 *           version or missing file (HTTP 4xx) fails at once.
 *           The log names every server it connects/redirects to.
 * Reboot  : after REBOOTING the cart says {"online":false,
 *           "reason":"update"} and disconnects cleanly (no Last Will).
 * Report  : retained JSON on .../ota/state:
 *           WAITING (+retry, retryInSec, reason while retrying),
 *           DOWNLOADING (+progress), REBOOTING, FAILED (+reason),
 *           ALREADY, then after the restart UPDATED or ROLLED_BACK.
 * ========================================================= */
#pragma once

#include <cstddef>
#include <cstdint>

namespace ota {

enum class State { Idle, Waiting, Downloading, Rebooting, Failed };

void init();                                   // at boot, after NVS
// Schedule an update. false + reason if refused right away.
bool request(const char* version, const char* url, char* why, size_t why_len);
void update();                                 // net task tick
void on_mqtt_connected();                      // confirms a freshly updated firmware

State state();
const char* name(State s);
const char* target();                          // version being installed / last asked
int retries();                                 // retries used so far (0..3)
uint32_t retry_in_s();                         // seconds until the next try (0 = not waiting)
bool report_due();                             // a state report is still to be sent

// Next report for .../ota/state (JSON), if one is due
bool take_report(char* out, size_t len);

} // namespace ota

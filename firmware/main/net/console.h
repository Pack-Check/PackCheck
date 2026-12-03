/* =========================================================
 * Module  : console (net)
 * Purpose : Commands typed in the serial monitor (USB):
 *             help       list commands
 *             show       cart ID, broker, login (password hidden),
 *                        firmware, Wi-Fi and MQTT state
 *             provision  enter / change cart ID, broker host, port,
 *                        MQTT username and password (Enter keeps
 *                        the current value, Ctrl+C aborts)
 *             clear      erase the provisioning (asks first)
 * Notes   : Own low-priority task; reading the serial port never
 *           blocks anything else. While a command asks questions,
 *           normal logs are muted so the prompts stay readable.
 * ========================================================= */
#pragma once

namespace console {

bool start();

} // namespace console

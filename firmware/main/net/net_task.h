/* =========================================================
 * Module  : net_task (net)
 * Purpose : The network task on core 0. Everything that can be
 *           slow (Wi-Fi connect, scans, later MQTT/TLS) runs here,
 *           so the app task on core 1 (sensors, buttons, screen
 *           decisions) never waits for the network.
 * Steps   : 9a Wi-Fi  |  9b MQTT + provisioning  |  9c offline queue
 * ========================================================= */
#pragma once

namespace net_task {

bool start();

} // namespace net_task

/* =========================================================
 * Module  : mqtt_link (net)
 * Purpose : The connection to the MQTT broker (backend).
 *           - TLS with the broker certificate VERIFIED against the
 *             certificate bundle in ESP-IDF (v1: setInsecure(), any
 *             server was trusted).
 *           - Broker, hotel ID, cart ID and login come from cart_config
 *             (USB provisioning). Changing them reconnects at once.
 *           - Subscribes  packcheck/v1/hotel/<hotelId>/cart/<id>/task  and  /mode
 *             -> parsed into net_bus::Command for the app task.
 *           - Publishes   packcheck/v1/hotel/<hotelId>/cart/<id>/status  when the app
 *             reports a change (no periodic status: the MQTT
 *             keep-alive ping proves the cart is alive). The first
 *             status after every connect also carries "fw", "rssi"
 *             and "up" (seconds since boot: a reboot lost any task).
 *           - Online state on  packcheck/v1/hotel/<hotelId>/cart/<id>/online  (retained):
 *             {"online":true} on connect, {"online":false} published by
 *             the BROKER (Last Will) if the cart vanishes (~45 s).
 *             Before restarting for a firmware update the cart itself
 *             publishes {"online":false,"reason":"update"} and
 *             disconnects cleanly (the broker then drops the Last Will).
 *             MQTT startup fails closed until the hotel-scoped username and password
 *             are provisioned; legacy topic formatting is not used for broker access.
 *           - Retained task messages are ignored (always stale).
 *           - Task events while offline are queued (16, RAM) and sent
 *             after the reconnect with "ago" (seconds since the event).
 * Threads : init()/update() in the NET task. state() from any task.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace mqtt_link {

enum class State : uint8_t {
    NotProvisioned,   // no cart ID / broker: type 'provision'
    WaitingForWifi,
    Connecting,       // includes wrong login / broker unreachable
    Connected,
};

struct Stats {
    uint32_t connects;          // successful MQTT_EVENT_CONNECTED events
    uint32_t disconnects;       // lost connections (broker drop or Wi-Fi loss while connected)
    uint32_t enqueue_failures;  // esp_mqtt_client_enqueue() returned < 0
    uint32_t queued;            // task events currently waiting in the offline queue
    uint32_t dropped_oldest;    // offline queue overflows (oldest event evicted)
};

void  init();
void  update();          // NET task, every ~50 ms
State state();
bool  connected();
Stats stats();           // snapshot safe to read from any task
const char* name(State s);
bool  goodbye_done();    // update restart: offline message sent, disconnected

} // namespace mqtt_link

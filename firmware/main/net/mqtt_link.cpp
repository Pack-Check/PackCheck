/* =========================================================
 * Module  : mqtt_link (net)
 * Purpose : See mqtt_link.h.
 * ========================================================= */
#include "net/mqtt_link.h"
#include "net/cart_config.h"
#include "net/net_bus.h"
#include "net/wifi.h"
#include "net/ota.h"
#include "core/clock.h"
#include "logic/mqtt_topics.h"
#include "logic/mqtt_recovery.h"
#include "logic/task_id.h"
#include "logic/task_refusal.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include "mqtt_client.h"
#include "esp_crt_bundle.h"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char* TAG = "mqtt";

namespace {

// ---------------------------------------------------------
// SECTION: Tuning
// ---------------------------------------------------------
constexpr int KEEPALIVE_S       = 30;     // broker declares the cart dead after ~45 s of silence
constexpr int RECONNECT_MS      = 5000;   // after a lost connection / failed attempt
constexpr int QOS               = 1;      // delivered at least once
constexpr uint32_t HELLO_WAIT_MS = 1500;  // after connecting: let retained mode arrive first
constexpr uint32_t RETRY_MS     = 1000;   // backoff before retrying failed enqueue/hello
constexpr std::size_t OFFLINE_QUEUE = 16; // task events kept while offline (RAM)
const char* const ONLINE_MSG    = "{\"online\":true}";
const char* const OFFLINE_MSG   = "{\"online\":false}";   // Last Will, sent by the broker
const char* const GOODBYE_MSG   = "{\"online\":false,\"reason\":\"update\"}";  // before an update restart

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
esp_mqtt_client_handle_t s_client = nullptr;
bool     s_started = false;
uint32_t s_gen = UINT32_MAX;             // cart_config generation in use
cart_config::Config s_cfg = {};
char s_client_id[logic::MQTT_CLIENT_SIZE];
char s_topic_status[logic::MQTT_TOPIC_SIZE], s_topic_task[logic::MQTT_TOPIC_SIZE];
char s_topic_mode[logic::MQTT_TOPIC_SIZE],   s_topic_online[logic::MQTT_TOPIC_SIZE];
char s_topic_ota[logic::MQTT_TOPIC_SIZE],    s_topic_ota_state[logic::MQTT_TOPIC_SIZE];

std::atomic<bool> s_connected{false};
std::atomic<bool> s_just_connected{false};
std::atomic<bool> s_goodbye_done{false};   // clean disconnect before an update restart
std::atomic<uint32_t> s_connects{0};
std::atomic<uint32_t> s_disconnects{0};
std::atomic<uint32_t> s_enqueue_failures{0};
std::atomic<uint32_t> s_queued{0};
std::atomic<uint32_t> s_dropped_oldest{0};
logic::MqttRecoveryState s_recovery = {};
std::atomic<mqtt_link::State> s_state{mqtt_link::State::NotProvisioned};

net_bus::Status s_latest = {};           // last status from the app
bool s_have_latest = false;

// Task events that happened while the backend couldn't hear us.
// Sent in order after the next connect, each with "ago" (seconds).
logic::OfflineQueue<net_bus::Status, OFFLINE_QUEUE> s_queue;
char   s_last_task_status[24] = "", s_last_task_id[logic::TASK_ID_SIZE] = "";

// ---------------------------------------------------------
// SECTION: Incoming messages (MQTT task context)
// ---------------------------------------------------------
bool topic_is(const esp_mqtt_event_handle_t e, const char* t)
{
    return e->topic_len == (int)strlen(t) && strncmp(e->topic, t, e->topic_len) == 0;
}

const char* str_item(cJSON* o, const char* key)
{
    cJSON* it = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(it) ? it->valuestring : nullptr;
}

void handle_message(esp_mqtt_event_handle_t e)
{
    // A retained task is always stale (stored on the broker, not just
    // sent): never act on it. The backend must not set Retain on tasks.
    // LIMITATION (MQTT 3.1.1): the flag is only set when the broker
    // REPLAYS a stored message at subscribe time. A retained task
    // published while the cart is already subscribed arrives with
    // retain = 0 and cannot be told apart from a normal task; it is
    // replayed (and ignored) only after the next reconnect. So the
    // broker must refuse retained publishes on .../task (ACL), see
    // documentation/mqtt-contract.md.
    if (e->retain && topic_is(e, s_topic_task)) {
        ESP_LOGW(TAG, "Retained task message ignored (%d bytes): tasks must not be "
                      "published with Retain", e->data_len);
        return;
    }
    if (e->data_len != e->total_data_len) {
        ESP_LOGW(TAG, "Message too big (%d bytes): ignored", e->total_data_len);
        return;
    }
    cJSON* root = cJSON_ParseWithLength(e->data, e->data_len);
    if (!cJSON_IsObject(root)) {
        ESP_LOGW(TAG, "Not valid JSON on %.*s: %.*s", e->topic_len, e->topic, e->data_len, e->data);
        cJSON_Delete(root);
        return;
    }

    net_bus::Command c = {};
    bool ok = false;
    if (topic_is(e, s_topic_task)) {
        const char* action = str_item(root, "action");
        const char* id = str_item(root, "taskId");
        if (!logic::task_id_fits(id)) {
            // Never shorten an ID: the status would carry a different one
            // and the backend could not match it. Ignore the message.
            ESP_LOGE(TAG, "Task message ignored: taskId longer than %d characters (%d)",
                     (int)logic::TASK_ID_MAX_LEN, (int)strlen(id));
            cJSON_Delete(root);
            return;
        }
        if (id) snprintf(c.task_id, sizeof c.task_id, "%s", id);
        if (action && strcmp(action, "cancel") == 0) {
            c.type = net_bus::CmdType::Cancel;
            ok = true;
            ESP_LOGI(TAG, "RX cancel (taskId \"%s\")", c.task_id);
        } else {
            cJSON* fl = cJSON_GetObjectItemCaseSensitive(root, "requestedFloor");
            const char* room = str_item(root, "requestedRoom");
            const char* type = str_item(root, "taskType");
            if (cJSON_IsNumber(fl) && room && type) {
                c.type  = net_bus::CmdType::Task;
                c.floor = fl->valueint;
                snprintf(c.room, sizeof c.room, "%s", room);
                snprintf(c.task_type, sizeof c.task_type, "%s", type);
                ok = true;
                ESP_LOGI(TAG, "RX task: floor %d, room %s, %s (taskId \"%s\")",
                         c.floor, c.room, c.task_type, c.task_id);
            } else {
                ESP_LOGW(TAG, "Task message missing requestedFloor/requestedRoom/taskType");
            }
        }
    } else if (topic_is(e, s_topic_ota)) {
        // Firmware update (team only: broker ACL + signed images).
        // Retained is fine: an already-installed version is ignored.
        const char* ver = str_item(root, "version");
        const char* url = str_item(root, "url");
        ESP_LOGI(TAG, "RX ota: version %s%s", ver ? ver : "?", e->retain ? " (retained)" : "");
        char why[80];
        ota::request(ver, url, why, sizeof why);
    } else if (topic_is(e, s_topic_mode)) {
        const char* mode = str_item(root, "mode");
        if (mode && (strcmp(mode, "MAINTENANCE") == 0 || strcmp(mode, "ACTIVE") == 0)) {
            c.type = net_bus::CmdType::Mode;
            c.maintenance = strcmp(mode, "MAINTENANCE") == 0;
            ok = true;
            ESP_LOGI(TAG, "RX mode %s%s", mode, e->retain ? " (retained)" : "");
        } else {
            ESP_LOGW(TAG, "Mode message must be {\"mode\":\"ACTIVE\"} or {\"mode\":\"MAINTENANCE\"}");
        }
    }
    cJSON_Delete(root);
    if (ok) net_bus::post_command(c);
}

void on_event(void*, esp_event_base_t, int32_t id, void* data)
{
    auto e = static_cast<esp_mqtt_event_handle_t>(data);
    switch ((esp_mqtt_event_id_t)id) {
        case MQTT_EVENT_CONNECTED: {
            uint32_t connects = ++s_connects;
            ESP_LOGI(TAG, "CONNECTED to %s:%u as \"%s\" (connects=%lu disconnects=%lu queued=%lu)",
                     s_cfg.host, s_cfg.port, s_client_id,
                     (unsigned long)connects,
                     (unsigned long)s_disconnects.load(),
                     (unsigned long)s_queued.load());
            esp_mqtt_client_subscribe(s_client, s_topic_task, QOS);
            esp_mqtt_client_subscribe(s_client, s_topic_mode, QOS);
            esp_mqtt_client_subscribe(s_client, s_topic_ota, QOS);
            esp_mqtt_client_enqueue(s_client, s_topic_online, ONLINE_MSG, 0, QOS, 1, true);
            s_connected = true;
            s_just_connected = true;
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
            if (s_connected.exchange(false)) {
                uint32_t disconnects = ++s_disconnects;
                ESP_LOGW(TAG, "DISCONNECTED: reconnecting in %d s (disconnects=%lu)",
                         RECONNECT_MS / 1000, (unsigned long)disconnects);
            }
            break;
        case MQTT_EVENT_DATA:
            handle_message(e);
            break;
        case MQTT_EVENT_ERROR:
            if (!e->error_handle) break;
            if (e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
                ESP_LOGE(TAG, "Broker refused the login (code %d): check username/password "
                              "with 'provision'", (int)e->error_handle->connect_return_code);
            } else if (e->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGW(TAG, "Cannot reach broker (TLS 0x%x, socket errno %d)",
                         (unsigned)e->error_handle->esp_tls_last_esp_err,
                         e->error_handle->esp_transport_sock_errno);
            }
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------
// SECTION: Outgoing status
// ---------------------------------------------------------
// hello: first status after a connect (+ fw, rssi, up)
// ago  : seconds since the event (queued while offline), -1 = live
bool publish(const net_bus::Status& s, bool hello, int ago = -1)
{
    cJSON* o = cJSON_CreateObject();
    if (!o) {
        s_enqueue_failures++;
        ESP_LOGW(TAG, "Status JSON allocation failed");
        return false;
    }
    cJSON_AddStringToObject(o, "taskStatus", s.task_status);
    if (s.task_id[0]) cJSON_AddStringToObject(o, "taskId", s.task_id);
    cJSON_AddStringToObject(o, "occupancy", s.occupied ? "OCCUPIED" : "EMPTY");
    cJSON_AddStringToObject(o, "motion", s.moving ? "MOVING" : "STATIONARY");
    cJSON_AddNumberToObject(o, "floor", s.floor);
    cJSON_AddNumberToObject(o, "battery", s.battery);
    cJSON_AddStringToObject(o, "fault", s.fault);
    if (s.refused[0]) cJSON_AddStringToObject(o, "refused", s.refused);
    if (hello) {
        cJSON_AddStringToObject(o, "fw", esp_app_get_description()->version);
        cJSON_AddNumberToObject(o, "rssi", wifi::rssi());
        cJSON_AddNumberToObject(o, "up", (double)(esp_timer_get_time() / 1000000));
    }
    if (ago >= 0) cJSON_AddNumberToObject(o, "ago", ago);
    char* json = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    if (!json) {
        s_enqueue_failures++;
        ESP_LOGW(TAG, "Status JSON print failed");
        return false;
    }
    int id = esp_mqtt_client_enqueue(s_client, s_topic_status, json, 0, QOS, 0, true);
    if (id < 0) {
        s_enqueue_failures++;
        ESP_LOGW(TAG, "Status not queued (rc=%d)", id);
    } else {
        ESP_LOGI(TAG, "TX %s", json);
    }
    cJSON_free(json);
    return id >= 0;
}

// ---------------------------------------------------------
// SECTION: Client life cycle
// ---------------------------------------------------------
void destroy_client()
{
    if (!s_client) return;
    esp_mqtt_client_stop(s_client);
    esp_mqtt_client_destroy(s_client);
    s_client = nullptr;
    s_started = false;
    s_connected = false;
    s_recovery.on_disconnected();
}

void create_client()
{
    s_cfg = cart_config::get();
    bool topics_ok =
        logic::build_cart_topic(s_topic_status, sizeof s_topic_status, s_cfg.hotel_id, s_cfg.cart_id, "status") &&
        logic::build_cart_topic(s_topic_task,   sizeof s_topic_task,   s_cfg.hotel_id, s_cfg.cart_id, "task") &&
        logic::build_cart_topic(s_topic_mode,   sizeof s_topic_mode,   s_cfg.hotel_id, s_cfg.cart_id, "mode") &&
        logic::build_cart_topic(s_topic_online, sizeof s_topic_online, s_cfg.hotel_id, s_cfg.cart_id, "online") &&
        logic::build_cart_topic(s_topic_ota,    sizeof s_topic_ota,    s_cfg.hotel_id, s_cfg.cart_id, "ota") &&
        logic::build_cart_topic(s_topic_ota_state, sizeof s_topic_ota_state, s_cfg.hotel_id, s_cfg.cart_id, "ota/state") &&
        logic::build_mqtt_client_id(s_client_id, sizeof s_client_id, s_cfg.hotel_id, s_cfg.cart_id);
    if (!topics_ok) {
        ESP_LOGE(TAG, "Invalid hotel_id/cart_id configuration; MQTT client not started");
        return;
    }
    if (s_cfg.hotel_id[0]) {
        if (!cart_config::valid_mqtt_username(s_cfg.hotel_id, s_cfg.cart_id, s_cfg.user)) {
            ESP_LOGE(TAG, "Invalid MQTT username \"%s\": expected cart-h%s-%s; MQTT client not started",
                     s_cfg.user, s_cfg.hotel_id, s_cfg.cart_id);
            return;
        }
        if (!cart_config::valid_mqtt_password(s_cfg.pass)) {
            ESP_LOGE(TAG, "MQTT password missing or too short (min %u chars); MQTT client not started",
                     (unsigned)logic::MQTT_PASS_MIN_LEN);
            return;
        }
    }

    esp_mqtt_client_config_t m = {};
    m.broker.address.hostname  = s_cfg.host;
    m.broker.address.port      = s_cfg.port;
    m.broker.address.transport = MQTT_TRANSPORT_OVER_SSL;
    m.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;   // verify the broker
    m.credentials.client_id    = s_client_id;     // scoped by hotel + cart when hotel_id is set
    m.credentials.username     = s_cfg.user[0] ? s_cfg.user : nullptr;
    m.credentials.authentication.password = s_cfg.pass[0] ? s_cfg.pass : nullptr;
    m.session.keepalive        = KEEPALIVE_S;
    m.session.last_will.topic  = s_topic_online;   // broker announces us offline
    m.session.last_will.msg    = OFFLINE_MSG;
    m.session.last_will.qos    = QOS;
    m.session.last_will.retain = 1;
    m.network.reconnect_timeout_ms = RECONNECT_MS;

    s_client = esp_mqtt_client_init(&m);
    if (!s_client) { ESP_LOGE(TAG, "Client init failed"); return; }
    esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, on_event, nullptr);
    if (s_cfg.hotel_id[0]) {
        ESP_LOGI(TAG, "Broker %s:%u, topics packcheck/v1/hotel/%s/cart/%s/...",
                 s_cfg.host, s_cfg.port, s_cfg.hotel_id, s_cfg.cart_id);
    } else {
        ESP_LOGW(TAG, "Hotel ID not set; using legacy topics packcheck/v1/cart/%s/... (broker %s:%u)",
                 s_cfg.cart_id, s_cfg.host, s_cfg.port);
    }
}

// ---------------------------------------------------------
// SECTION: Offline queue (task events only)
// ---------------------------------------------------------
// A "task event" = the task status or task ID changed, or a refusal.
// Occupancy / battery / fault changes are not queued: the status sent
// after the reconnect already carries their current value.
bool is_task_event(const net_bus::Status& s)
{
    return logic::is_task_event(s_have_latest,
                                s_last_task_status,
                                s_last_task_id,
                                s.task_status,
                                s.task_id,
                                s.refused);
}

void remember_task(const net_bus::Status& s)
{
    snprintf(s_last_task_status, sizeof s_last_task_status, "%s", s.task_status);
    snprintf(s_last_task_id, sizeof s_last_task_id, "%s", s.task_id);
}

void queue_push(const net_bus::Status& s)
{
    if (s_queue.push(s, clock_ms::now())) {
        s_dropped_oldest++;
        ESP_LOGW(TAG, "Offline queue full: oldest event dropped");
    }
    s_queued = static_cast<uint32_t>(s_queue.size());
    ESP_LOGI(TAG, "Offline: kept %s%s%s (%u queued)", s.task_status,
             s.refused[0] ? " refused " : "", s.refused, (unsigned)s_queue.size());
}

bool queue_flush()
{
    if (!s_queue.empty()) {
        ESP_LOGI(TAG, "Sending %u event(s) from while offline", (unsigned)s_queue.size());
    }
    while (!s_queue.empty()) {
        const auto& q = s_queue.front();
        if (!publish(q.item, false, logic::ago_seconds(clock_ms::now(), q.at_ms))) {
            s_recovery.on_enqueue_failed(clock_ms::now());
            ESP_LOGW(TAG, "Offline flush paused: %u event(s) remain queued (retry in %lu ms)",
                     (unsigned)s_queue.size(), (unsigned long)RETRY_MS);
            return false;
        }
        s_queue.pop();
        s_queued = static_cast<uint32_t>(s_queue.size());
    }
    s_recovery.on_flush_succeeded();
    return true;
}

} // namespace

namespace mqtt_link {

void init() {}

void update()
{
    // Provisioning changed (or first run): rebuild the client
    uint32_t gen = cart_config::generation();
    if (gen != s_gen) {
        s_gen = gen;
        // Queued events belong to the cart ID they happened under: a new
        // ID must not report them. Broker/login changes keep the queue.
        // (First provisioning: old ID "" -> events are this cart's: kept.)
        const cart_config::Config next = cart_config::get();
        if (s_cfg.cart_id[0] &&
                (strcmp(s_cfg.cart_id, next.cart_id) != 0 ||
                 strcmp(s_cfg.hotel_id, next.hotel_id) != 0) &&
                !s_queue.empty()) {
            ESP_LOGW(TAG, "Cart namespace changed (%s/%s -> %s/%s): %u offline event(s) dropped",
                     s_cfg.hotel_id[0] ? s_cfg.hotel_id : "-",
                     s_cfg.cart_id,
                     next.hotel_id[0] ? next.hotel_id : "-",
                     next.cart_id[0] ? next.cart_id : "none",
                     (unsigned)s_queue.size());
            s_queue.clear();
            s_queued = 0;
        }
        destroy_client();
        if (cart_config::provisioned()) create_client();
    }

    // Follow Wi-Fi: no futile broker attempts (and no error spam)
    // while Wi-Fi is down; connect at once when it comes back.
    bool wifi_ok = wifi::connected();
    if (s_client && !s_started && wifi_ok) {
        if (esp_mqtt_client_start(s_client) == ESP_OK) {
            s_started = true;
            ESP_LOGI(TAG, "Wi-Fi up: connecting to the broker");
        }
    } else if (s_client && s_started && !wifi_ok) {
        bool was_connected = s_connected.exchange(false);
        esp_mqtt_client_stop(s_client);
        s_started = false;
        s_connected = false;
        s_recovery.on_disconnected();
        if (was_connected) s_disconnects++;
        ESP_LOGW(TAG, "Wi-Fi down: MQTT paused until Wi-Fi is back");
    }

    uint32_t now_ms = clock_ms::now();
    if (s_just_connected.exchange(false)) {
        s_recovery.on_connected(now_ms);      // wait for a retained mode first
    }
    if (!s_connected) s_recovery.on_disconnected();

    // Status from the app: send if connected (and hello done and queue empty).
    // Otherwise keep the newest, and queue task events so none is lost.
    net_bus::Status st;
    while (net_bus::next_status(st)) {
        bool live = s_recovery.can_publish_live(s_connected, s_queue.size());
        bool event = is_task_event(st);
        if (live) {
            if (!publish(st, false) && event) {
                queue_push(st);
                s_recovery.on_enqueue_failed(clock_ms::now());
            }
        } else if (event) {
            queue_push(st);
        }
        char prev_task_id[logic::TASK_ID_SIZE];
        snprintf(prev_task_id, sizeof prev_task_id, "%s",
                 s_have_latest ? s_latest.task_id : "");
        if (!st.refused[0]) {
            remember_task(st);
        }
        s_latest = st;
        logic::sanitize_latest_after_publish(
                s_latest.task_id,
                sizeof s_latest.task_id,
                s_latest.refused,
                s_have_latest,
                prev_task_id);
        s_have_latest = true;
    }
    if (s_connected) {
        ota::on_mqtt_connected();                      // confirms a fresh update (no rollback)
        char rep[256];
        if (ota::take_report(rep, sizeof rep)) {
            ESP_LOGI(TAG, "TX ota/state %s", rep);
            esp_mqtt_client_enqueue(s_client, s_topic_ota_state, rep, 0, QOS, 1, true);
        }
        // Update installed: once REBOOTING is out, say goodbye and disconnect
        // cleanly, so the backend knows at once (no Last Will ~45 s later).
        static uint32_t rebooting_at = 0;          // REBOOTING handed to the MQTT task
        bool rebooting = ota::state() == ota::State::Rebooting && !ota::report_due();
        if (rebooting && !rebooting_at) rebooting_at = clock_ms::now() | 1;
        if (rebooting && !s_goodbye_done && clock_ms::elapsed(rebooting_at, 1000)) {   // let it go out first
            esp_mqtt_client_publish(s_client, s_topic_online, GOODBYE_MSG, 0, QOS, 1);  // waits until sent
            esp_mqtt_client_disconnect(s_client);
            ESP_LOGI(TAG, "TX online %s, disconnected cleanly (restarting for the update)", GOODBYE_MSG);
            s_goodbye_done = true;
        }
    }

    now_ms = clock_ms::now();
    if (s_recovery.flush_due(s_connected, s_queue.size(), now_ms, HELLO_WAIT_MS, RETRY_MS)) {
        queue_flush();                                 // what happened while offline, in order
    }
    if (s_recovery.hello_due(s_connected, s_queue.size(), clock_ms::now(), HELLO_WAIT_MS, RETRY_MS)) {
        if (s_have_latest && publish(s_latest, true)) {
            s_recovery.on_hello_sent();                // current status + fw/rssi/up delivered
        } else {
            s_recovery.on_enqueue_failed(clock_ms::now());
        }
    }

    State now = !s_client   ? State::NotProvisioned
              : !wifi_ok    ? State::WaitingForWifi
              : s_connected ? State::Connected
                            : State::Connecting;
    s_state = now;
}

State state()     { return s_state; }
bool  goodbye_done() { return s_goodbye_done; }
bool  connected() { return s_connected; }
Stats stats()
{
    return {
        s_connects.load(),
        s_disconnects.load(),
        s_enqueue_failures.load(),
        s_queued.load(),
        s_dropped_oldest.load(),
    };
}

const char* name(State s)
{
    switch (s) {
        case State::NotProvisioned: return "NOT_PROVISIONED";
        case State::WaitingForWifi: return "WAITING_FOR_WIFI";
        case State::Connecting:     return "CONNECTING";
        case State::Connected:      return "CONNECTED";
    }
    return "?";
}

} // namespace mqtt_link

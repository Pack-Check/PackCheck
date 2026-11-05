#include "MQTTManager.h"
#include "SecurityManager.h"
#include "Config.h"
#include "DisplayPowerManager.h"
#include <ArduinoJson.h>
#include "FloorManager.h"
#include "ModeManager.h"
#include "DGUS.h"
#include "DisplayManager.h"
#include "Buzzer.h"
#include "BSSIDHasher.h"
#include "NetworkManager.h"

namespace
{
const unsigned long WIFI_SCAN_RETRY_INTERVAL_MS = 5000;
}

MQTTManager* MQTTManager::instance = nullptr;

MQTTManager mqtt;

MQTTManager::MQTTManager()
    : mqttClient(wifiClient)
{
    instance = this;
}

void MQTTManager::begin()
{
    wifiClient.setInsecure();
    mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
    mqttClient.setCallback(MQTTManager::callback);
}

void MQTTManager::loop()
{
    updateWifiScanState(getTaskStatus());

    if (WiFi.status() != WL_CONNECTED)
    {
        return;
    }

    if (!mqttClient.connected())
    {
        reconnect();
        return;
    }

    mqttClient.loop();
}

bool MQTTManager::isConnected()
{
    return mqttClient.connected();
}

void MQTTManager::updateWifiScanState(TaskStatus task)
{
    // Never start or process a scan while a task is active.
    if (task != TASK_IDLE || WiFi.status() != WL_CONNECTED)
    {
        return;
    }

    if (wifiScanInFlight)
    {
        int scanResult = WiFi.scanComplete();

        if (scanResult == WIFI_SCAN_RUNNING)
        {
            return;
        }

        wifiScanInFlight = false;

        if (scanResult >= 0)
        {
            std::vector<WifiApInfo> updatedBssids;
            const String targetSSID = WiFi.SSID();

            for (int i = 0; i < scanResult; i++)
            {
                if (WiFi.SSID(i) != targetSSID)
                {
                    continue;
                }

                WifiApInfo ap;
                ap.mac = WiFi.BSSIDstr(i);
                ap.rssi = WiFi.RSSI(i);
                updatedBssids.push_back(ap);
            }

            // Replace the cache only after a completed scan. On scan failure,
            // retain the last known list.
            cachedBssids.swap(updatedBssids);
            WiFi.scanDelete();
        }
        else if (scanResult == WIFI_SCAN_FAILED)
        {
            // Failed scans must not erase the last known results.
            WiFi.scanDelete();
        }

        return;
    }

    if (millis() - lastWifiScanAttempt < WIFI_SCAN_RETRY_INTERVAL_MS)
    {
        return;
    }

    lastWifiScanAttempt = millis();
    int scanStatus = WiFi.scanNetworks(true, false, false, 80);
    wifiScanInFlight = (scanStatus == WIFI_SCAN_RUNNING);
}

void MQTTManager::reconnect()
{
    // Never attempt MQTT while Wi-Fi is disconnected.
    if (WiFi.status() != WL_CONNECTED)
    {
        Serial.println("MQTT reconnect skipped: Wi-Fi disconnected.");
        return;
    }

    Serial.print("Connecting to HiveMQ... ");

    String mqttUsername = securityManager.getMqttUsername();
    String mqttPassword = securityManager.getMqttPassword();

    if (mqttUsername.isEmpty() || mqttPassword.isEmpty())
    {
        Serial.println("ERROR: MQTT credentials not provisioned.");
        return;
    }

    if (mqttClient.connect(
            CART_ID,
            mqttUsername.c_str(),
            mqttPassword.c_str()))
    {
        Serial.println("Connected.");

        mqttClient.subscribe(MQTT_TASK_TOPIC);
        mqttClient.subscribe(MQTT_FLOOR_TOPIC);
        mqttClient.subscribe(MQTT_MODE_TOPIC);

        Serial.println("MQTT subscriptions complete.");
    }
    else
    {
        Serial.print("Failed. rc = ");
        Serial.println(mqttClient.state());
    }
}

void MQTTManager::publishStatus(
    OccupancyStatus occupancy,
    MotionStatus motion,
    TaskStatus task,
    uint8_t battery,
    const String& bssid)
{
    if (!mqttClient.connected())
        return;

    const char* taskString;

    switch (task)
    {
        case TASK_IDLE:               taskString = "IDLE";               break;
        case TASK_WAITING_FOR_ACCEPT: taskString = "WAITING_FOR_ACCEPT"; break;
        case TASK_WAITING:            taskString = "WAITING";            break;
        case TASK_IN_PROGRESS:        taskString = "IN_PROGRESS";        break;
        case TASK_CART_REACHED_GUEST: taskString = "CART_REACHED_GUEST"; break;
        case TASK_COMPLETED:          taskString = "COMPLETED";          break;
        default:                      taskString = "UNKNOWN";            break;
    }

    JsonDocument doc;

    doc["taskStatus"] = taskString;
    doc["occupancy"]  = (occupancy == CART_OCCUPIED) ? "OCCUPIED" : "EMPTY";
    doc["motion"]     = (motion == CART_MOVING) ? "MOVING" : "STATIONARY";
    doc["battery"]    = battery;

    JsonArray bssids = doc["bssids"].to<JsonArray>();

    for (const WifiApInfo& ap : cachedBssids)
    {
        JsonObject item = bssids.add<JsonObject>();
        item["mac"] = ap.mac;
        item["rssi"] = ap.rssi;
    }

    char payload[2048];
    serializeJson(doc, payload);

    if (mqttClient.publish(MQTT_STATUS_TOPIC, payload))
    {
        Serial.print("Published: ");
        Serial.println(payload);
    }
    else
    {
        Serial.println("Failed to publish MQTT status.");
    }
}

void MQTTManager::handleMessage(
    char* topic,
    byte* payload,
    unsigned int length)
{
    JsonDocument doc;

    DeserializationError error = deserializeJson(doc, payload, length);

    if (error)
    {
        Serial.print("JSON Parse Failed: ");
        Serial.println(error.c_str());
        return;
    }

    Serial.print("MQTT Topic : ");
    Serial.println(topic);

    if (strcmp(topic, MQTT_TASK_TOPIC) == 0)
    {
        TaskData task;
        task.requestedFloor = doc["requestedFloor"] | 0;
        task.requestedRoom  = String((const char*)doc["requestedRoom"]);
        task.taskType       = String((const char*)doc["taskType"]);

        Serial.println("========== NEW TASK ==========");
        Serial.print("Requested Floor : "); Serial.println(task.requestedFloor);
        Serial.print("Requested Room  : "); Serial.println(task.requestedRoom);
        Serial.print("Task Type       : "); Serial.println(task.taskType);

        if (assignTask(task))
        {
            Serial.println("Task Assigned Successfully");
            Serial.println("BUZZER: TASK REQUEST ALERT STARTED.");
            displayPowerOn();
            showRequestPage();
            resetDisplayIdleTimer();
        }
        else
        {
            Serial.println("Task Assignment Failed");
        }
    }
    else if (strcmp(topic, MQTT_FLOOR_TOPIC) == 0)
    {
        int floor = doc["floor"] | 0;
        setCurrentFloor(floor);

        Serial.println("========== FLOOR UPDATE ==========");
        Serial.print("Current Floor : ");
        Serial.println(getCurrentFloor());
    }
    else if (strcmp(topic, MQTT_MODE_TOPIC) == 0)
    {
        String mode = String((const char*)doc["mode"]);

        if (mode == "ACTIVE")
            setCartMode(MODE_ACTIVE);
        else if (mode == "MAINTENANCE")
            setCartMode(MODE_MAINTENANCE);

        Serial.println("========== MODE UPDATE ==========");
        Serial.println(getCartMode() == MODE_ACTIVE ? "ACTIVE" : "MAINTENANCE");
    }
}

void MQTTManager::callback(
    char* topic,
    byte* payload,
    unsigned int length)
{
    if (instance)
    {
        instance->handleMessage(topic, payload, length);
    }
}

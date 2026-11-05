#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <vector>

#include "Motion.h"
#include "Occupancy.h"
#include "TaskManager.h"

struct WifiApInfo
{
    String mac;
    int rssi;
};

class MQTTManager
{
public:
    MQTTManager();

    void begin();
    void loop();

    bool isConnected();

    void publishStatus(
        OccupancyStatus occupancy,
        MotionStatus motion,
        TaskStatus task,
        uint8_t battery,
        const String& bssid);

private:
    WiFiClientSecure wifiClient;
    PubSubClient mqttClient;

    std::vector<WifiApInfo> cachedBssids;
    bool wifiScanInFlight = false;
    unsigned long lastWifiScanAttempt = 0;

    void updateWifiScanState(TaskStatus task);
    void reconnect();
    void handleMessage(char* topic, byte* payload, unsigned int length);

    static MQTTManager* instance;
    static void callback(char* topic, byte* payload, unsigned int length);
};

extern MQTTManager mqtt;

#endif

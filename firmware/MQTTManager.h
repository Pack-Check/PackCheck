#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

#include "Motion.h"
#include "Occupancy.h"
#include "TaskManager.h"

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

    void reconnect();
    void handleMessage(char* topic, byte* payload, unsigned int length);

    static MQTTManager* instance;
    static void callback(char* topic, byte* payload, unsigned int length);
};

extern MQTTManager mqtt;

#endif
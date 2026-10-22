#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>

#include "Config.h"
#include "OTAManager.h"

static bool otaStarted = false;

void initOTA()
{
    if (WiFi.status() != WL_CONNECTED)
    {
        Serial.println("OTA: Wi-Fi not connected.");
        return;
    }

    if (otaStarted)
    {
        return;
    }

    ArduinoOTA.setHostname(OTA_HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);

    ArduinoOTA.onStart([]()
    {
        Serial.println("OTA: Update started.");
    });

    ArduinoOTA.onEnd([]()
    {
        Serial.println("\nOTA: Update completed.");
    });

    ArduinoOTA.onProgress(
        [](unsigned int progress, unsigned int total)
        {
            if (total == 0)
                return;

            Serial.printf(
                "OTA Progress: %u%%\r",
                (progress * 100U) / total
            );
        }
    );

    ArduinoOTA.onError([](ota_error_t error)
    {
        Serial.printf("\nOTA Error: %u\n", error);
    });

    ArduinoOTA.begin();

    otaStarted = true;

    Serial.println("OTA: Ready.");
    Serial.print("OTA Hostname: ");
    Serial.println(OTA_HOSTNAME);

    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());
}

void handleOTA()
{
    if (WiFi.status() != WL_CONNECTED)
    {
        otaStarted = false;
        return;
    }

    if (!otaStarted)
    {
        initOTA();
    }

    if (otaStarted)
    {
        ArduinoOTA.handle();
    }
}
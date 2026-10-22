#ifndef SECURITY_MANAGER_H
#define SECURITY_MANAGER_H

#include <Arduino.h>

class SecurityManager
{
public:
    bool begin();

    String getMqttUsername();
    String getMqttPassword();
    String getHmacKey();

    bool hasCredentials();

    bool saveCredentials(
    const String& mqttUsername,
    const String& mqttPassword,
    const String& hmacKey
    );
    bool provisionFromSerial();

private:
    bool initialized = false;
};

extern SecurityManager securityManager;

#endif
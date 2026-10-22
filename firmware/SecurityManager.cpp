#include "SecurityManager.h"
#include <Preferences.h>

static Preferences securityPreferences;

SecurityManager securityManager;

bool SecurityManager::begin()
{
    if (initialized)
    {
        return true;
    }

    // First try read-only access.
    if (securityPreferences.begin("packcheck_sec", true))
    {
        initialized = true;
        return true;
    }

    // Namespace does not exist yet.
    // Create it with write access.
    if (!securityPreferences.begin("packcheck_sec", false))
    {
        return false;
    }

    // Close writable session.
    securityPreferences.end();

    // Reopen read-only for normal operation.
    if (!securityPreferences.begin("packcheck_sec", true))
    {
        return false;
    }

    initialized = true;
    return true;
}

String SecurityManager::getMqttUsername()
{
    if (!initialized)
    {
        return "";
    }

    return securityPreferences.getString("mqttUser", "");
}

String SecurityManager::getMqttPassword()
{
    if (!initialized)
    {
        return "";
    }

    return securityPreferences.getString("mqttPass", "");
}

String SecurityManager::getHmacKey()
{
    if (!initialized)
    {
        return "";
    }

    return securityPreferences.getString("hmacKey", "");
}

bool SecurityManager::hasCredentials()
{
    return !getMqttUsername().isEmpty() &&
           !getMqttPassword().isEmpty() &&
           !getHmacKey().isEmpty();
}

bool SecurityManager::saveCredentials(
    const String& mqttUsername,
    const String& mqttPassword,
    const String& hmacKey
)
{
    // Close the read-only session first
    securityPreferences.end();

    // Reopen with write access
    if (!securityPreferences.begin("packcheck_sec", false))
    {
        initialized = false;
        return false;
    }

    bool success = true;

    if (securityPreferences.putString("mqttUser", mqttUsername) == 0)
    {
        success = false;
    }

    if (securityPreferences.putString("mqttPass", mqttPassword) == 0)
    {
        success = false;
    }

    if (securityPreferences.putString("hmacKey", hmacKey) == 0)
    {
        success = false;
    }

    // Close the write session
    securityPreferences.end();

    // Reopen read-only for normal operation
    if (!securityPreferences.begin("packcheck_sec", true))
    {
        initialized = false;
        return false;
    }

    initialized = true;

    return success;
}

bool SecurityManager::provisionFromSerial()
{
    Serial.println();
    Serial.println("===== PackCheck Security Provisioning =====");
    Serial.println("Enter each value and press Enter.");
    Serial.println("Sensitive values will NOT be printed.");
    Serial.println();

    auto readLine = []() -> String
    {
        while (!Serial.available())
        {
            delay(10);
        }

        String value = Serial.readStringUntil('\n');

        // Remove CR that may be present with Windows CRLF.
        if (value.endsWith("\r"))
        {
            value.remove(value.length() - 1);
        }

        return value;
    };

    Serial.println("MQTT Username:");
    String mqttUsername = readLine();

    Serial.println("MQTT Password:");
    String mqttPassword = readLine();

    Serial.println("HMAC Secret:");
    String hmacKey = readLine();

    if (mqttUsername.isEmpty() ||
        mqttPassword.isEmpty() ||
        hmacKey.isEmpty())
    {
        Serial.println("ERROR: One or more values are empty.");
        return false;
    }

    if (!saveCredentials(mqttUsername, mqttPassword, hmacKey))
    {
        Serial.println("ERROR: Failed to store credentials.");
        return false;
    }

    Serial.println();
    Serial.println("Credentials stored successfully.");
    Serial.println("==========================================");
    Serial.println();

    return true;
}
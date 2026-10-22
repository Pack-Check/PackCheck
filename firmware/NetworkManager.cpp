#include "NetworkManager.h"
#include "DisplayManager.h"
#include <WiFi.h>
#include "Config.h"
#include <WiFiManager.h>

bool previousState = false;
WiFiManager wm;
String savedSSID;

void initWiFi()
{
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    savedSSID = wm.getWiFiSSID();
    Serial.print("Saved Wi-Fi SSID: ");
    Serial.println(savedSSID);

    pinMode(WIFI_SETUP_BUTTON, INPUT_PULLUP);

    // Force Wi-Fi setup if button is held during boot
    if (digitalRead(WIFI_SETUP_BUTTON) == LOW)
    {
        Serial.println("Wi-Fi setup mode");
        wm.resetSettings();

        bool connected = wm.autoConnect("PackCheck-Setup");
        previousState = connected;

        if (connected)
        {
            Serial.println("WiFi Connected");
            Serial.print("IP Address: ");    Serial.println(WiFi.localIP());
            Serial.print("Connected BSSID: "); Serial.println(WiFi.BSSIDstr());
            showOnlinePage();
        }
        else
        {
            Serial.println("WiFi Connection Failed");
            showOfflinePage();
        }

        return;
    }

    // Normal operation: let WiFiManager load previously saved credentials.
    Serial.println("Scanning for saved Wi-Fi network...");

    int networks  = WiFi.scanNetworks();
    int bestRSSI  = -999;
    String bestBSSID = "";

    for (int i = 0; i < networks; i++)
    {
        if (WiFi.SSID(i) == savedSSID)
        {
            int rssi = WiFi.RSSI(i);
            Serial.print("Found AP: "); Serial.print(WiFi.BSSIDstr(i));
            Serial.print(" | RSSI: "); Serial.println(rssi);

            if (rssi > bestRSSI)
            {
                bestRSSI    = rssi;
                bestBSSID   = WiFi.BSSIDstr(i);
            }
        }
    }

    if (bestBSSID.length() > 0)
    {
        Serial.println("Selecting strongest AP:");
        Serial.print("BSSID: "); Serial.println(bestBSSID);
        Serial.print("RSSI: ");  Serial.println(bestRSSI);

        WiFi.begin(savedSSID.c_str(), wm.getWiFiPass().c_str());
    }

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000)
    {
        delay(100);
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.println("WiFi Connected");
        Serial.print("IP Address: ");    Serial.println(WiFi.localIP());
        Serial.print("Connected BSSID: "); Serial.println(WiFi.BSSIDstr());
        showOnlinePage();
        previousState = true;
        return;
    }

    Serial.println("WiFi Connection Failed");
    previousState = false;
    showOfflinePage();
}

void checkWiFi()
{
    static unsigned long lastRecoveryAttempt = 0;
    static unsigned long connectionStartTime = 0;
    static unsigned long lastStatusPrint     = 0;
    static bool          recoveryInProgress  = false;

    const unsigned long RECOVERY_INTERVAL  = 10000;
    const unsigned long CONNECTION_TIMEOUT = 20000;

    wl_status_t status = WiFi.status();

    // -----------------------------------------
    // WIFI CONNECTED
    // -----------------------------------------
    if (status == WL_CONNECTED)
    {
        recoveryInProgress = false;

        if (!previousState)
        {
            previousState = true;
            Serial.println("[WIFI] Reconnected successfully.");
            Serial.print("[WIFI] IP: ");    Serial.println(WiFi.localIP());
            Serial.print("[WIFI] BSSID: "); Serial.println(WiFi.BSSIDstr());
            showOnlinePage();
        }

        return;
    }

    // -----------------------------------------
    // WIFI DISCONNECTED
    // -----------------------------------------
    if (previousState)
    {
        previousState = false;
        Serial.println("[WIFI] Connection lost.");
        showOfflinePage();
    }

    // -----------------------------------------
    // MONITOR ACTIVE CONNECTION ATTEMPT
    // -----------------------------------------
    if (recoveryInProgress)
    {
        if (millis() - lastStatusPrint >= 3000)
        {
            lastStatusPrint = millis();
            Serial.print("[WIFI] Connecting... status = ");
            Serial.println((int)WiFi.status());
        }

        if (millis() - connectionStartTime < CONNECTION_TIMEOUT)
            return;

        Serial.println("[WIFI] Connection attempt timed out.");
        recoveryInProgress = false;
        WiFi.disconnect(false, false);
        lastRecoveryAttempt = millis();
        return;
    }

    // -----------------------------------------
    // WAIT BEFORE NEXT ATTEMPT
    // -----------------------------------------
    if (millis() - lastRecoveryAttempt < RECOVERY_INTERVAL)
        return;

    // -----------------------------------------
    // CHECK CREDENTIALS
    // -----------------------------------------
    String password = wm.getWiFiPass();

    if (savedSSID.isEmpty() || password.isEmpty())
    {
        Serial.println("[WIFI] Recovery cannot start.");
        Serial.print("[WIFI] Saved SSID: ");
        Serial.println(savedSSID.isEmpty() ? "<EMPTY>" : savedSSID);
        Serial.print("[WIFI] Password available: ");
        Serial.println(password.isEmpty() ? "NO" : "YES");
        lastRecoveryAttempt = millis();
        return;
    }

    // -----------------------------------------
    // START CONNECTION ATTEMPT
    // -----------------------------------------
    lastRecoveryAttempt = millis();
    Serial.println("[WIFI] Starting recovery...");
    Serial.print("[WIFI] Target SSID: "); Serial.println(savedSSID);

    WiFi.disconnect(false, false);
    delay(200);

    connectionStartTime = millis();
    recoveryInProgress  = true;

    WiFi.begin(savedSSID.c_str(), password.c_str());
    Serial.println("[WIFI] WiFi.begin() called.");
}

bool isWiFiConnected()
{
    return WiFi.status() == WL_CONNECTED;
}

#include "DisplayPowerManager.h"
#include "Config.h"
#include "DisplayManager.h"
#include "TFTDisplay.h"
#include <WiFi.h>

static bool displayPowered = false;
static unsigned long lastDisplayActivity = 0;

static const unsigned long DISPLAY_IDLE_TIMEOUT_MS = 30000;


// =====================================================
// INITIALIZE DISPLAY POWER MANAGER
// =====================================================

void initDisplayPowerManager()
{
    pinMode(DISPLAY_POWER_PIN, OUTPUT);

    /*
     * Display must be ON during boot.
     */
    digitalWrite(DISPLAY_POWER_PIN, HIGH);

    displayPowered = true;
    lastDisplayActivity = millis();

    Serial.println("DISPLAY POWER: ON");
}


// =====================================================
// INITIALIZE DISPLAY WAKE BUTTON
// =====================================================

void initDisplayWakeButton()
{
    pinMode(DISPLAY_WAKE_BUTTON_PIN, INPUT_PULLUP);

    Serial.println("DISPLAY WAKE BUTTON INITIALIZED");
}


// =====================================================
// DISPLAY POWER ON
// =====================================================
void displayPowerOn()
{
    if (displayPowered)
    {
        return;
    }

    Serial.println("DISPLAY POWER: ON");

    digitalWrite(DISPLAY_POWER_PIN, HIGH);

    /*
     * Give the TFT hardware time to power up.
     */
    delay(100);

    /*
     * Reinitialize the TFT controller after power
     * has been removed and restored.
     */
    initTFT();

    displayPowered = true;
    lastDisplayActivity = millis();

    Serial.println("DISPLAY POWER: ON COMPLETE");
}
// void displayPowerOn()
// {
//     /*
//      * IMPORTANT:
//      *
//      * If the display is already ON, do absolutely
//      * nothing. This prevents unnecessary GPIO changes,
//      * delays, and DWIN reboots.
//      */
//     if (displayPowered)
//     {
//         return;
//     }

//     Serial.println("DISPLAY POWER: ON");

//     digitalWrite(DISPLAY_POWER_PIN, HIGH);

//     /*
//      * DWIN completely reboots when power is restored.
//      * Give it enough time to boot before sending any
//      * page commands.
//      */
//     delay(1500);

//     displayPowered = true;
//     lastDisplayActivity = millis();

//     Serial.println("DISPLAY POWER: ON COMPLETE");
// }


// =====================================================
// DISPLAY POWER OFF
// =====================================================

void displayPowerOff()
{
    /*
     * Already OFF → nothing to do.
     */
    if (!displayPowered)
    {
        return;
    }

    Serial.println("DISPLAY POWER: OFF");

    digitalWrite(DISPLAY_POWER_PIN, LOW);

    displayPowered = false;

    Serial.println("DISPLAY POWER: OFF COMPLETE");
}


// =====================================================
// DISPLAY POWER STATE
// =====================================================

bool isDisplayPowered()
{
    return displayPowered;
}


// =====================================================
// DISPLAY ACTIVITY
// =====================================================

void notifyDisplayActivity()
{
    lastDisplayActivity = millis();
}


// =====================================================
// RESET IDLE TIMER
// =====================================================

void resetDisplayIdleTimer()
{
    lastDisplayActivity = millis();

    Serial.println("Display inactivity timer restarted.");
}


// =====================================================
// DISPLAY IDLE TIMER
// =====================================================

void updateDisplayPowerManager(bool allowIdleTimeout)
{
    if (!displayPowered)
    {
        return;
    }

    /*
     * Application currently requires the display.
     * Therefore automatic power-off is forbidden.
     */
    if (!allowIdleTimeout)
    {
        return;
    }

    if (millis() - lastDisplayActivity >= DISPLAY_IDLE_TIMEOUT_MS)
    {
        Serial.println("Display idle timeout reached.");

        displayPowerOff();
    }
}


// =====================================================
// DISPLAY WAKE BUTTON
// =====================================================

void handleDisplayWakeButton()
{
    static bool lastButtonState = HIGH;

    bool currentButtonState =
        digitalRead(DISPLAY_WAKE_BUTTON_PIN);

    /*
     * Detect button press.
     */
    if (lastButtonState == HIGH &&
        currentButtonState == LOW)
    {
        delay(20);

        if (digitalRead(DISPLAY_WAKE_BUTTON_PIN) == LOW)
        {
            Serial.println("Display wake button pressed.");

            /*
             * If display is already ON this returns
             * immediately without unnecessary power
             * cycling.
             */
            displayPowerOn();

            /*
             * Only after power restoration do we send
             * the home page.
             *
             * If the display was already ON, this still
             * simply navigates to the appropriate home
             * page without power-cycling the display.
             */
            delay(100);

            showCurrentHomePage();

            resetDisplayIdleTimer();
        }
    }

    lastButtonState = currentButtonState;
}
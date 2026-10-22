#include <WiFi.h>
#include "Occupancy.h"
#include "Config.h"
#include "DGUS.h"
#include "DisplayManager.h"
#include "DummyData.h"
#include "TouchHandler.h"
#include "NetworkManager.h"
#include "MQTTManager.h"
#include "TOFSensor.h"
#include "MPUManager.h"
#include "Calibration.h"
#include "Motion.h"
#include "TaskManager.h"
#include "ModeManager.h"
#include "DisplayPowerManager.h"
#include "SensorPowerManager.h"
#include "Buzzer.h"
#include "BatteryManager.h"
#include "SecurityManager.h"
#include "esp_system.h"
#include "TFTDisplay.h"
#include "Buttons.h"
#include "OTAManager.h"

// =====================================================
// TASK COMPLETION STATE
// =====================================================

bool waitingForCompleteTask = false;
unsigned long completeTaskTimer = 0;

bool showingCompletedPage = false;
unsigned long completedPageTimer = 0;

bool previousDisplayProtected = false;

const unsigned long TASK_BUTTON_TIMEOUT = 5000;

// =====================================================
// TOUCH HANDLERS
// =====================================================

void handleCompleteTaskTouch()
{
    if (!waitingForCompleteTask)
    {
        Serial.println("Complete Task touch ignored.");
        return;
    }

    waitingForCompleteTask = false;
    Serial.println("Complete Task button pressed.");

    showCompletedPage();
    showingCompletedPage = true;
    completedPageTimer   = millis();
}

void handleReturnHomeTouch()
{
    if (!showingCompletedPage)
    {
        Serial.println("Return Home touch ignored.");
        return;
    }

    showingCompletedPage = false;
    Serial.println("Return Home button pressed.");

    resetTask();

    mqtt.publishStatus(
        getLatestIdleOccupancy(),
        CART_STATIONARY,
        TASK_IDLE,
        getBatteryPercentage(),
        WiFi.BSSIDstr());

    Serial.println("TASK_IDLE MQTT status published after resetTask().");

    if (WiFi.status() == WL_CONNECTED)
        showOnlinePage();
    else
        showOfflinePage();
}

// =====================================================
// SECURITY PROVISIONING
// =====================================================

void checkSecurityProvisioning()
{
    const unsigned long PROVISION_WINDOW_MS = 5000;

    Serial.println();
    Serial.println("Security provisioning window: 5 seconds");
    Serial.println("Type PROVISION and press Enter to enter provisioning mode.");

    unsigned long startTime = millis();

    while (millis() - startTime < PROVISION_WINDOW_MS)
    {
        if (Serial.available())
        {
            String command = Serial.readStringUntil('\n');
            command.trim();

            if (command == "PROVISION")
            {
                Serial.println("Entering security provisioning mode...");

                if (!securityManager.begin())
                {
                    Serial.println("Security manager initialization failed.");
                    return;
                }

                if (securityManager.provisionFromSerial())
                    Serial.println("Security provisioning completed.");
                else
                    Serial.println("Security provisioning failed.");

                return;
            }
        }

        delay(10);
    }

    Serial.println("No provisioning command received.");
}

// =====================================================
// SETUP
// =====================================================

void setup()
{
    Serial.begin(115200);

    Serial.print("RESET REASON: ");
    Serial.println(esp_reset_reason());

    checkSecurityProvisioning();

    initDisplayPowerManager();
    initDisplayWakeButton();
    initCalibrationPageButton();
    initCalibrationButton();
    initAcceptRequestButton();
    initTFT();

    initModeManager();
    initialiseDummyData();

    showTFTBootPage();

    initWiFi();
    initOTA();

    if (!securityManager.begin())
        Serial.println("Security manager initialization failed!");
    else
        Serial.println("Security manager initialized.");

    mqtt.begin();

    if (!initTOFSensors())
    {
        Serial.println("TOF initialization failed!");
        displayPowerOn();
        jumpToPage(PAGE_SENSORS_FAILED);
        return;
    }

    if (!initMPU())
    {
        Serial.println("MPU6050 initialization failed!");
        displayPowerOn();
        jumpToPage(PAGE_SENSORS_FAILED);
        return;
    }

    if (!initCalibration())
    {
        Serial.println("Calibration invalid or not available.");
        Serial.println("Opening Calibration Alert page.");

        displayPowerOn();
        showTFTPositionChangedPage();

        // Block until calibration is complete
        while (!getCalibration().calibrated)
        {
            handleCalibrationPageButton();
            handleCalibrationButton();

            if (isCalibrationPageOpen())
                updateTFTCalibrationPage();

            // Calibration is active – keep display awake
            resetDisplayIdleTimer();

            delay(20);
        }

        Serial.println("Calibration completed.");

        /*
         * Calibration is now valid. The application will return to normal
         * idle/home behavior and the inactivity timer will start from there.
         */
        resetDisplayIdleTimer();
    }

    showCurrentHomePage();
    initOccupancy();
    initMotion();
    initTaskManager();
    initSensorPowerManager();
    initBuzzer();
    initBatteryManager();
}

// =====================================================
// LOOP
// =====================================================

void loop()
{
    handleOTA();
    updateBuzzer();
    handleDisplayWakeButton();
    handleCalibrationPageButton();
    handleCalibrationButton();
    handleAcceptRequestButton();

    updateSensorPowerManager();

    // Update calibration page diagnostics at 10 Hz
    static unsigned long lastDiagnosticUpdate = 0;

    if (isCalibrationPageOpen() && millis() - lastDiagnosticUpdate >= 100)
    {
        lastDiagnosticUpdate = millis();
        updateTFTCalibrationPage();
    }

    checkWiFi();
    mqtt.loop();

    // =====================================================
    // CALIBRATION VALIDATION (every 500 ms)
    // =====================================================

    static unsigned long lastCalibrationCheck = 0;

    if (millis() - lastCalibrationCheck >= 500)
    {
        lastCalibrationCheck = millis();

        if (getCalibration().calibrated)
        {
            if (!validateCalibration())
            {
                Serial.println("Device angle changed!");
                Serial.println("Opening Calibration Alert page.");

                // Ensure display is powered; no-op if already ON
                displayPowerOn();
                delay(100);   // Allow DWIN to stabilize if it was powered OFF

                showTFTPositionChangedPage();

                // Keep display alive while calibration alert is shown
                resetDisplayIdleTimer();
            }
        }
    }

    // =====================================================
    // SENSOR READS
    // =====================================================

    TaskStatus task = getTaskStatus();

    OccupancyStatus occupancy =
        areSensorsActive() ? getOccupancyStatus()
                           : getLatestIdleOccupancy();
    MotionStatus motion = CART_STATIONARY;

    if (task >= TASK_WAITING)
    {
        motion = getMotionStatus();
        task   = updateTaskStatus(occupancy, motion);
    }

    // =====================================================
    // TASK COMPLETION
    // =====================================================

    if (task == TASK_COMPLETED &&
        !waitingForCompleteTask &&
        !showingCompletedPage)
    {
        waitingForCompleteTask = true;
        completeTaskTimer      = millis();

        Serial.println("Task completed.");
        Serial.println("Waiting 5 seconds for Complete Task button...");
    }

    if (waitingForCompleteTask)
    {
        if (millis() - completeTaskTimer >= TASK_BUTTON_TIMEOUT)
        {
            waitingForCompleteTask = false;
            Serial.println("No Complete Task button response.");
            Serial.println("Opening Completed page.");

            showCompletedPage();
            showingCompletedPage = true;
            completedPageTimer   = millis();
        }
    }

    if (showingCompletedPage)
    {
        if (millis() - completedPageTimer >= TASK_BUTTON_TIMEOUT)
        {
            showingCompletedPage = false;
            Serial.println("Completed page timeout. Returning to idle.");

            resetTask();

            mqtt.publishStatus(
                getLatestIdleOccupancy(),
                CART_STATIONARY,
                TASK_IDLE,
                getBatteryPercentage(),
                WiFi.BSSIDstr());

            Serial.println("TASK_IDLE MQTT status published after resetTask().");

            if (WiFi.status() == WL_CONNECTED)
                showOnlinePage();
            else
                showOfflinePage();
        }
    }

    // =====================================================
    // DISPLAY STATE MANAGEMENT
    // =====================================================

    task = getTaskStatus();

    bool displayProtected =
        task != TASK_IDLE              ||
        !getCalibration().calibrated   ||
        isCalibrationPageOpen()        ||
        currentPage == PAGE_DIAGNOSTIC ||
        currentPage == PAGE_CALIBRATION_ALERT ||
        currentPage == PAGE_SENSORS_FAILED;

    if (displayProtected)
    {
        // Application currently requires the display
        if (!isDisplayPowered())
            displayPowerOn();
    }
    else
    {
        /*
         * We have returned to normal IDLE / HOME.
         * If the previous state required the display, start a fresh
         * inactivity timer so the cart doesn't immediately go dark.
         */
        if (previousDisplayProtected)
            resetDisplayIdleTimer();

        // Only normal IDLE/HOME is allowed to time out
        updateDisplayPowerManager(true);
    }

    previousDisplayProtected = displayProtected;

    // =====================================================
    // ACTIVE TASK MQTT PUBLISHING (every 1.5 s)
    // =====================================================

    static unsigned long lastTaskPublish = 0;

    if (task != TASK_IDLE)
    {
        if (millis() - lastTaskPublish >= 1500)
        {
            lastTaskPublish = millis();
            mqtt.publishStatus(occupancy, motion, task, getBatteryPercentage(), WiFi.BSSIDstr());
        }
    }
    else
    {
        /*
         * TASK_IDLE:
         *   Idle MQTT publishing is handled exclusively by SensorPowerManager
         *   after the 40-second sensor measurement.
         *
         * Resetting lastTaskPublish here prevents a burst publish on the
         * next task if the cart has been idle for a long time.
         */
        lastTaskPublish = millis();
    }

    delay(20);
}
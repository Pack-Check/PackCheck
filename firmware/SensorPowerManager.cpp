#include "SensorPowerManager.h"
#include "BatteryManager.h"
#include "TOFSensor.h"
#include "MPUManager.h"
#include "TaskManager.h"
#include "Calibration.h"
#include "DisplayManager.h"
#include "DGUS.h"
#include "MQTTManager.h"
#include "Buttons.h"
static bool sensorsActive = false;

// True when calibration/diagnostic/task requires continuous sensors.
static bool continuousMode = false;

static unsigned long lastIdleSensorCheck = 0;

static const unsigned long SENSOR_IDLE_INTERVAL_MS = 8000;
// Latest occupancy result determined during
// the most recent 40-second idle sensor cycle.
static OccupancyStatus latestIdleOccupancy = CART_EMPTY;



// =====================================================
// INITIALIZE
// =====================================================

void initSensorPowerManager()
{
    /*
     * Sensors have already been initialized by setup().
     */
    sensorsActive = true;

    /*
     * At boot we consider the sensors to be in
     * continuous mode initially.
     */
    continuousMode = true;

    lastIdleSensorCheck = millis();

    Serial.println("SENSOR POWER MANAGER INITIALIZED.");
}


// =====================================================
// WAKE ALL SENSORS
// =====================================================

void requestSensorsOn()
{
    /*
     * Already active.
     *
     * Do not unnecessarily reinitialize sensors.
     */
    if (sensorsActive)
    {
        return;
    }

    Serial.println("SENSOR POWER: ON");

    /*
     * Wake MPU first.
     */
    if (!wakeMPU())
    {
        Serial.println("SENSOR POWER: MPU WAKE FAILED.");
    }

    /*
     * Wake and reinitialize TOF1 + TOF2.
     */
    if (!wakeTOFSensors())
    {
        Serial.println("SENSOR POWER: TOF WAKE FAILED.");
    }

    sensorsActive = true;

    Serial.println("SENSOR POWER: ALL SENSORS ACTIVE.");
}


// =====================================================
// SLEEP ALL SENSORS
// =====================================================

void requestSensorsOff()
{
    /*
     * Already OFF.
     */
    if (!sensorsActive)
    {
        return;
    }

    Serial.println("SENSOR POWER: OFF");

    /*
     * Turn TOFs off first.
     */
    sleepTOFSensors();

    /*
     * Then put MPU into sleep.
     */
    sleepMPU();

    sensorsActive = false;

    Serial.println("SENSOR POWER: ALL SENSORS OFF.");
}


// =====================================================
// SENSOR POWER STATE
// =====================================================

bool areSensorsActive()
{
    return sensorsActive;
}

OccupancyStatus getLatestIdleOccupancy()
{
    return latestIdleOccupancy;
}


// =====================================================
// UPDATE SENSOR POWER MANAGER
// =====================================================

void updateSensorPowerManager()
{
    /*
     * -------------------------------------------------
     * DETERMINE CONTINUOUS-ON CONDITIONS
     * -------------------------------------------------
     */

    bool calibrationRequired =
        !getCalibration().calibrated;

    bool diagnosticOpen =
        (currentPage == PAGE_DIAGNOSTIC);

    bool taskActive =
        (getTaskStatus() != TASK_IDLE);

    // bool continuousRequired =
    //     calibrationRequired ||
    //     diagnosticOpen ||
    //     taskActive;
    bool calibrationPageOpen = isCalibrationPageOpen();

    bool continuousRequired =
    calibrationRequired ||
    calibrationPageOpen ||
    diagnosticOpen ||
    taskActive;


    /*
     * -------------------------------------------------
     * CONTINUOUS SENSOR MODE
     * -------------------------------------------------
     */

    if (continuousRequired)
    {
        if (!continuousMode)
        {
            Serial.println(
                "SENSOR POWER: ENTERING CONTINUOUS MODE");

            continuousMode = true;
        }

        /*
         * Sensors must remain ON.
         */
        requestSensorsOn();

        /*
         * Prevent the idle timer from running while
         * continuous operation is required.
         */
        lastIdleSensorCheck = millis();

        return;
    }


    /*
     * -------------------------------------------------
     * CONTINUOUS -> IDLE TRANSITION
     * -------------------------------------------------
     */

    if (continuousMode)
    {
        continuousMode = false;

        /*
         * Start the 40-second timer from the exact
         * moment the continuous condition ended.
         */
        lastIdleSensorCheck = millis();

        Serial.println(
            "SENSOR POWER: ENTERING IDLE MODE");

        /*
         * We no longer need the sensors continuously.
         *
         * Turn them OFF now.
         */
        requestSensorsOff();

        return;
    }


    /*
     * -------------------------------------------------
     * IDLE MODE
     * -------------------------------------------------
     *
     * Sensors are normally OFF.
     */

    if (millis() - lastIdleSensorCheck <
        SENSOR_IDLE_INTERVAL_MS)
    {
        return;
    }


    /*
     * -------------------------------------------------
     * 40-SECOND SENSOR CHECK
     * -------------------------------------------------
     */

    Serial.println();
    Serial.println(
        "================================");

    Serial.println(
        "SENSOR POWER: 40 SECOND CHECK");

    Serial.println(
        "================================");


    /*
     * Wake all sensors.
     */
    requestSensorsOn();
    /*
    * Start every 40-second measurement with
    * a fresh occupancy filter.
    */
    resetOccupancyFilter();


    /*
     * Give the sensors a little time to stabilize
     * after reinitialization.
     */
    delay(50);


    /*
     * -------------------------------------------------
     * READ REAL SENSOR DATA
     * -------------------------------------------------
     */

    /*
    * -------------------------------------------------
    * SENSOR STABILIZATION
    * -------------------------------------------------
    */

    delay(50);


    /*
    * -------------------------------------------------
    * TAKE MULTIPLE REAL SENSOR SAMPLES
    * -------------------------------------------------
    *
    * Occupancy requires 3 consecutive samples.
    * Motion also depends on consecutive MPU readings.
    */
    OccupancyStatus occupancy = CART_EMPTY;
    MotionStatus motion = CART_STATIONARY;

    int distance1 = 0;
    int distance2 = 0;

    unsigned long occupancyCheckStart = millis();

    while (millis() - occupancyCheckStart < 6500)
    {
        //distance1 = readTOF1();
        //distance2 = readTOF2();

        occupancy = getOccupancyStatus();
        motion = getMotionStatus();
        mqtt.loop();
        distance1 = getLastTOF1();
        distance2 = getLastTOF2();
        Serial.print("40s check | TOF1: ");
        Serial.print(distance1);
        Serial.print(" mm | TOF2: ");
        Serial.print(distance2);
        Serial.print(" mm | Occupancy: ");

        if (occupancy == CART_OCCUPIED)
        {
            Serial.print("OCCUPIED");
        }
        else
        {
            Serial.print("EMPTY");
        }

        Serial.print(" | Motion: ");

        if (motion == CART_MOVING)
        {
            Serial.println("MOVING");
        }
        else
        {
            Serial.println("STATIONARY");
        }

        delay(20);
    }
    // OccupancyStatus occupancy = CART_EMPTY;
    // MotionStatus motion = CART_STATIONARY;

    // int distance1 = 0;
    // int distance2 = 0;

    // for (int i = 0; i < 3; i++)
    // {
    //     distance1 = readTOF1();
    //     distance2 = readTOF2();

    //     /*
    //     * getOccupancyStatus() reads the TOFs itself
    //     * and updates its internal 3-sample filter.
    //     */
    //     occupancy = getOccupancyStatus();

    //     /*
    //     * getMotionStatus() reads the MPU and compares
    //     * against the previous acceleration magnitude.
    //     */
    //     motion = getMotionStatus();

    //     Serial.print("40s sample ");
    //     Serial.print(i + 1);
    //     Serial.print(" | TOF1: ");
    //     Serial.print(distance1);
    //     Serial.print(" mm | TOF2: ");
    //     Serial.print(distance2);
    //     Serial.print(" mm | Occupancy: ");

    //     if (occupancy == CART_OCCUPIED)
    //     {
    //         Serial.print("OCCUPIED");
    //     }
    //     else
    //     {
    //         Serial.print("EMPTY");
    //     }

    //     Serial.print(" | Motion: ");

    //     if (motion == CART_MOVING)
    //     {
    //         Serial.println("MOVING");
    //     }
    //     else
    //     {
    //         Serial.println("STATIONARY");
    //     }

    //     delay(100);
    // }


    /*
    * -------------------------------------------------
    * PRINT FINAL 40-SECOND RESULT
    * -------------------------------------------------
    */

    Serial.print("40s Occupancy: ");

    if (occupancy == CART_OCCUPIED)
    {
        Serial.println("OCCUPIED");
    }
    else
    {
        Serial.println("EMPTY");
    }


    Serial.print("40s Motion: ");

    if (motion == CART_MOVING)
    {
        Serial.println("MOVING");
    }
    else
    {
        Serial.println("STATIONARY");
    }

    /*
    * Store the final occupancy result from this
    * 40-second sensor cycle.
    */
    latestIdleOccupancy = occupancy;

    /*
    * -------------------------------------------------
    * PUBLISH ONE MQTT STATUS
    * -------------------------------------------------
    */

    TaskStatus task = getTaskStatus();

    mqtt.publishStatus(
        occupancy,
        motion,
        task,
        getBatteryPercentage(),
        WiFi.BSSIDstr());

    Serial.println(
        "40s MQTT status published.");
    /*
     * -------------------------------------------------
     * TURN SENSORS OFF
     * -------------------------------------------------
 */

    requestSensorsOff();


    /*
     * Start a fresh 40-second interval.
     */
    lastIdleSensorCheck = millis();


    Serial.println(
        "SENSOR POWER: 40 SECOND CYCLE COMPLETE");
}
#include "TOFSensor.h"
#include "Config.h"

#include <Arduino.h>
#include <Wire.h>
#include <VL53L0X.h>

VL53L0X tof1;
VL53L0X tof2;

// =====================================================
// INITIALIZE TOF1
// =====================================================

static bool initializeTOF1()
{
    Serial.println("Initializing TOF1...");

    /*
     * After XSHUT reset the physical VL53L0X
     * returns to its default address 0x29.
     *
     * The C++ object may still remember 0x30
     * from the previous initialization.
     *
     * Therefore reset the object's address before init().
     */
    tof1.setAddress(0x29);

    tof1.setTimeout(500);

    if (!tof1.init())
    {
        Serial.println("Failed to initialize TOF1");
        return false;
    }

    /*
     * Move TOF1 away from the default address
     * so TOF2 can use 0x29.
     */
    // tof1.setAddress(TOF1_ADDRESS);

    // tof1.startContinuous();
    tof1.setAddress(TOF1_ADDRESS);

    // Long-range mode: target is ~1 m away (default mode gives 8190/8191)
    tof1.setSignalRateLimit(0.1);
    tof1.setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 18);
    tof1.setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 14);

    // Timing budget must be set AFTER the VCSEL periods
    tof1.setMeasurementTimingBudget(TOF_TIMING_BUDGET_US);
    tof1.startContinuous();

    Serial.println("TOF1 initialized.");

    return true;
}


// =====================================================
// INITIALIZE TOF2
// =====================================================

static bool initializeTOF2()
{
    Serial.println("Initializing TOF2...");

    /*
     * TOF2 always wakes at the default address 0x29.
     */
    tof2.setAddress(0x29);

    tof2.setTimeout(500);

    if (!tof2.init())
    {
        Serial.println("Failed to initialize TOF2");
        return false;
    }

    /*
     * TOF2 remains at 0x29.
     */
    // tof2.startContinuous();

    // Long-range mode
    tof2.setSignalRateLimit(0.1);
    tof2.setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 18);
    tof2.setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 14);

    tof2.setMeasurementTimingBudget(TOF_TIMING_BUDGET_US);
    tof2.startContinuous();

    Serial.println("TOF2 initialized.");

    return true;
}


// =====================================================
// INITIAL SENSOR INITIALIZATION
// =====================================================

bool initTOFSensors()
{
    Serial.println("Initializing TOF sensors...");

    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setClock(300000);

    pinMode(TOF1_XSHUT_PIN, OUTPUT);
    pinMode(TOF2_XSHUT_PIN, OUTPUT);

    /*
     * Put BOTH sensors into shutdown first.
     */
    digitalWrite(TOF1_XSHUT_PIN, LOW);
    digitalWrite(TOF2_XSHUT_PIN, LOW);

    delay(20);

    /*
     * -------------------------------------------------
     * TOF1
     * -------------------------------------------------
     */

    digitalWrite(TOF1_XSHUT_PIN, HIGH);

    delay(20);

    if (!initializeTOF1())
    {
        Serial.println("TOF1 initialization failed!");
        return false;
    }

    /*
     * -------------------------------------------------
     * TOF2
     * -------------------------------------------------
     */

    digitalWrite(TOF2_XSHUT_PIN, HIGH);

    delay(20);

    if (!initializeTOF2())
    {
        Serial.println("TOF2 initialization failed!");
        return false;
    }

    Serial.println("Both TOF sensors initialized.");

    return true;
}


// int readTOF1()
// {
//     int distance =
//         tof1.readRangeContinuousMillimeters();

//     if (tof1.timeoutOccurred())
//     {
//         Serial.println(
//             "TOF1 ERROR: Measurement timeout."
//         );

//         return -1;
//     }

//     if (distance <= 0 || distance == 65535)
//     {
//         Serial.print("TOF1 INVALID: ");
//         Serial.println(distance);

//         return -1;
//     }

//     return distance;
// }


// int readTOF2()
// {
//     int distance =
//         tof2.readRangeContinuousMillimeters();

//     if (tof2.timeoutOccurred())
//     {
//         Serial.println(
//             "TOF2 ERROR: Measurement timeout."
//         );

//         return -1;
//     }

//     if (distance <= 0 || distance == 65535)
//     {
//         Serial.print("TOF2 INVALID: ");
//         Serial.println(distance);

//         return -1;
//     }

//     return distance;
// }

// =====================================================
// FILTERED READS  (median-of-5 + EMA, hold last good value)
// =====================================================

struct TofFilter
{
    int  buf[TOF_MEDIAN_WINDOW];
    int  count = 0;
    int  idx = 0;
    float ema = -1.0f;
    int  lastGood = -1;
};

static TofFilter f1, f2;

static int medianOf(const int *src, int n)
{
    int t[TOF_MEDIAN_WINDOW];
    for (int i = 0; i < n; i++) t[i] = src[i];
    for (int i = 1; i < n; i++)            // insertion sort, n <= 5
    {
        int v = t[i], j = i - 1;
        while (j >= 0 && t[j] > v) { t[j + 1] = t[j]; j--; }
        t[j + 1] = v;
    }
    return t[n / 2];
}

static int filteredRead(VL53L0X &tof, TofFilter &f, const char *name)
{
    int raw = tof.readRangeContinuousMillimeters();

    bool bad = tof.timeoutOccurred() ||
               raw <= 0 ||
               raw >= TOF_MAX_VALID_MM;     // 8190/8191/65535 = no target / error

    if (bad)
    {
        Serial.print(name);
        Serial.print(" INVALID: ");
        Serial.println(raw);
        return f.lastGood;                  // hold last good value, never inject -1 spikes
    }

    // Median filter removes single-sample spikes
    f.buf[f.idx] = raw;
    f.idx = (f.idx + 1) % TOF_MEDIAN_WINDOW;
    if (f.count < TOF_MEDIAN_WINDOW) f.count++;
    int med = medianOf(f.buf, f.count);

    // EMA smooths remaining jitter
    if (f.ema < 0) f.ema = med;
    else           f.ema += TOF_EMA_ALPHA * (med - f.ema);

    f.lastGood = (int)(f.ema + 0.5f);
    return f.lastGood;
}

static void resetFilter(TofFilter &f)
{
    f.count = 0; f.idx = 0; f.ema = -1.0f; f.lastGood = -1;
}

int readTOF1() { return filteredRead(tof1, f1, "TOF1"); }
int readTOF2() { return filteredRead(tof2, f2, "TOF2"); }

// Last filtered values (no new I2C read) - for logging
int getLastTOF1() { return f1.lastGood; }
int getLastTOF2() { return f2.lastGood; }


// =====================================================
// SLEEP TOF SENSORS
// =====================================================

bool sleepTOFSensors()
{
    Serial.println("TOF: ENTERING SHUTDOWN");

    /*
     * Stop continuous measurements first.
     */
    tof1.stopContinuous();
    tof2.stopContinuous();

    delay(10);

    /*
     * Hardware shutdown.
     */
    digitalWrite(TOF1_XSHUT_PIN, LOW);
    digitalWrite(TOF2_XSHUT_PIN, LOW);

    Serial.println("TOF: SHUTDOWN COMPLETE");

    return true;
}


// =====================================================
// WAKE TOF SENSORS
// =====================================================

bool wakeTOFSensors()
{
    Serial.println("TOF: WAKING AND REINITIALIZING");

    /*
     * Keep BOTH sensors OFF initially.
     *
     * This is important because both sensors
     * temporarily use the default address 0x29.
     */
    digitalWrite(TOF1_XSHUT_PIN, LOW);
    digitalWrite(TOF2_XSHUT_PIN, LOW);

    delay(20);

    /*
     * -------------------------------------------------
     * WAKE TOF1 FIRST
     * -------------------------------------------------
     */

    digitalWrite(TOF1_XSHUT_PIN, HIGH);

    delay(20);

    /*
     * Critical:
     *
     * After XSHUT reset the physical sensor is at 0x29,
     * while tof1 may still remember TOF1_ADDRESS.
     *
     * initializeTOF1() resets it to 0x29 before init().
     */
    if (!initializeTOF1())
    {
        Serial.println("TOF1 reinitialization failed!");
        return false;
    }

    /*
     * TOF1 is now at TOF1_ADDRESS (0x30).
     *
     * TOF2 can now safely wake at 0x29.
     */

    digitalWrite(TOF2_XSHUT_PIN, HIGH);

    delay(20);

    if (!initializeTOF2())
    {
        Serial.println("TOF2 reinitialization failed!");
        return false;
    }

    // Serial.println("TOF: WAKE COMPLETE");
        resetFilter(f1);
    resetFilter(f2);

    Serial.println("TOF: WAKE COMPLETE");

    return true;
}



// #include "TOFSensor.h"
// #include "Config.h"

// #include <Wire.h>
// #include <VL53L0X.h>

// VL53L0X tof1;
// VL53L0X tof2;
// bool initTOFSensors()
// {
//     Wire.begin(I2C_SDA, I2C_SCL);
//     Wire.setClock(400000);

//     pinMode(TOF1_XSHUT_PIN, OUTPUT);
//     pinMode(TOF2_XSHUT_PIN, OUTPUT);

//     digitalWrite(TOF1_XSHUT_PIN, LOW);
//     digitalWrite(TOF2_XSHUT_PIN, LOW);

//     delay(20);

//     // Wake TOF1
//     digitalWrite(TOF1_XSHUT_PIN, HIGH);
//     delay(20);

//     tof1.setTimeout(500);

//     if (!tof1.init())
//     {
//         Serial.println("Failed to initialize TOF1");
//         return false;
//     }

//     tof1.setAddress(TOF1_ADDRESS);

//     // Wake TOF2
//     digitalWrite(TOF2_XSHUT_PIN, HIGH);
//     delay(20);

//     tof2.setTimeout(500);

//     if (!tof2.init())
//     {
//         Serial.println("Failed to initialize TOF2");
//         return false;
//     }

//     tof1.startContinuous();
//     tof2.startContinuous();

//     Serial.println("Both TOF sensors initialized");

//     return true;
// }

// int readTOF1()
// {
//     return tof1.readRangeContinuousMillimeters();
// }

// int readTOF2()
// {
//     return tof2.readRangeContinuousMillimeters();
// }
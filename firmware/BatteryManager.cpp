#include "BatteryManager.h"

#include <Wire.h>

#define MAX17043_ADDR 0x36
#define REG_VCELL     0x02

// =====================================================
// CALIBRATION
// =====================================================

static const float MAX17043_VOLTAGE_OFFSET = 0.41f;

// LiPo voltage limits
static const float BATTERY_MAX_V = 4.20f;
static const float BATTERY_MIN_V = 3.00f;


// =====================================================
// INITIALIZATION
// =====================================================

bool initBatteryManager()
{
    delay(100);

    Wire.beginTransmission(MAX17043_ADDR);

    if (Wire.endTransmission() != 0)
    {
        Serial.println("MAX17043 NOT FOUND!");
        return false;
    }

    Serial.println("MAX17043 INITIALIZED.");

    return true;
}


// =====================================================
// READ 16-BIT REGISTER
// =====================================================

static uint16_t readRegister16(uint8_t reg)
{
    Wire.beginTransmission(MAX17043_ADDR);

    Wire.write(reg);

    byte error = Wire.endTransmission(false);

    if (error != 0)
    {
        Serial.print("MAX17043 I2C ERROR: ");
        Serial.println(error);

        return 0;
    }

    Wire.requestFrom(MAX17043_ADDR, 2);

    if (Wire.available() != 2)
    {
        Serial.println("MAX17043 READ FAILED.");

        return 0;
    }

    uint16_t value = 0;

    value = ((uint16_t)Wire.read() << 8);
    value |= Wire.read();

    return value;
}


// =====================================================
// BATTERY VOLTAGE
// =====================================================

float getBatteryVoltage()
{
    uint16_t vcell = readRegister16(REG_VCELL);

    Serial.print("MAX17043 Raw VCELL: 0x");
    Serial.println(vcell, HEX);

    Serial.print("MAX17043 Raw VCELL decimal: ");
    Serial.println(vcell);

    if (vcell == 0)
    {
        Serial.println("MAX17043 VCELL READ = 0");
        return 0.0f;
    }

    float rawVoltage =
        vcell * 1.25f / 1000.0f;

    float calibratedVoltage =
        rawVoltage + MAX17043_VOLTAGE_OFFSET;

    Serial.print("MAX17043 Raw Voltage: ");
    Serial.print(rawVoltage, 3);
    Serial.println(" V");

    Serial.print("MAX17043 Calibrated Voltage: ");
    Serial.print(calibratedVoltage, 3);
    Serial.println(" V");

    return calibratedVoltage;
}


// =====================================================
// VOLTAGE → BATTERY PERCENTAGE
// =====================================================

static float voltageToPercent(float voltage)
{
    if (voltage >= BATTERY_MAX_V)
    {
        return 100.0f;
    }

    if (voltage <= BATTERY_MIN_V)
    {
        return 0.0f;
    }

    struct Point
    {
        float voltage;
        float percentage;
    };

    static const Point curve[] =
    {
        {3.00f,   0.0f},
        {3.50f,  10.0f},
        {3.60f,  20.0f},
        {3.65f,  30.0f},
        {3.70f,  40.0f},
        {3.75f,  50.0f},
        {3.80f,  60.0f},
        {3.90f,  70.0f},
        {3.95f,  80.0f},
        {4.05f,  90.0f},
        {4.20f, 100.0f}
    };

    for (int i = 0; i < 10; i++)
    {
        if (voltage >= curve[i].voltage &&
            voltage <= curve[i + 1].voltage)
        {
            float ratio =
                (voltage - curve[i].voltage) /
                (curve[i + 1].voltage -
                 curve[i].voltage);

            return curve[i].percentage +
                   ratio *
                   (curve[i + 1].percentage -
                    curve[i].percentage);
        }
    }

    return 0.0f;
}


// =====================================================
// BATTERY PERCENTAGE
// =====================================================

uint8_t getBatteryPercentage()
{
    float voltage = getBatteryVoltage();

    float percentage = voltageToPercent(voltage);

    return (uint8_t)round(percentage);
}
#include "MPUManager.h"
#include "Config.h"

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>

Adafruit_MPU6050 mpu;

float pitch = 0.0;
float roll = 0.0;
float accelX = 0.0;
float accelY = 0.0;
float accelZ = 0.0;

bool initMPU()
{
    if (!mpu.begin(MPU6050_ADDRESS))
    {
        Serial.println("MPU6050 not found!");
        return false;
    }

    mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
    mpu.setGyroRange(MPU6050_RANGE_250_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

    Serial.println("MPU6050 initialized");

    return true;
}

static void updateAngles()
{
    sensors_event_t accel, gyro, temp;

    mpu.getEvent(&accel, &gyro, &temp);
    accelX = accel.acceleration.x;
    accelY = accel.acceleration.y;
    accelZ = accel.acceleration.z;
    roll = atan2(accel.acceleration.y,
                 accel.acceleration.z) * 180.0 / PI;

    pitch = atan2(-accel.acceleration.x,
                  sqrt(accel.acceleration.y * accel.acceleration.y +
                       accel.acceleration.z * accel.acceleration.z)) * 180.0 / PI;
}

float getPitch()
{
    updateAngles();
    return pitch;
}

float getRoll()
{
    updateAngles();
    return roll;
}

float getAccelX()
{
    updateAngles();
    return accelX;
}

float getAccelY()
{
    updateAngles();
    return accelY;
}

float getAccelZ()
{
    updateAngles();
    return accelZ;
}
bool sleepMPU()
{
    Serial.println("MPU6050: ENTERING SLEEP");

    Wire.beginTransmission(MPU6050_ADDRESS);

    // MPU6050 Power Management 1 register
    Wire.write(0x6B);

    // Set SLEEP bit
    Wire.write(0x40);

    if (Wire.endTransmission() != 0)
    {
        Serial.println("MPU6050 sleep command FAILED.");
        return false;
    }

    delay(50);

    Serial.println("MPU6050 SLEEP CONFIRMED.");

    return true;
}

bool wakeMPU()
{
    Serial.println("MPU6050: WAKING");

    Wire.beginTransmission(MPU6050_ADDRESS);

    // MPU6050 Power Management 1 register
    Wire.write(0x6B);

    // Wake MPU and select PLL clock
    Wire.write(0x01);

    if (Wire.endTransmission() != 0)
    {
        Serial.println("MPU6050 wake command FAILED.");
        return false;
    }

    delay(100);

    Serial.println("MPU6050 WAKE CONFIRMED.");

    return true;
}
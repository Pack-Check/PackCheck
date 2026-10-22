#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <Arduino.h>

struct CalibrationData
{
    int tof1;
    int tof2;
    float pitch;
    float roll;
    bool calibrated;
};

bool initCalibration();

bool calibrateSensors();

bool validateCalibration();

CalibrationData getCalibration();

#endif
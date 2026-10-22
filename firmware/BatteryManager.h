#ifndef BATTERY_MANAGER_H
#define BATTERY_MANAGER_H

#include <Arduino.h>

bool initBatteryManager();

float getBatteryVoltage();
uint8_t getBatteryPercentage();

#endif
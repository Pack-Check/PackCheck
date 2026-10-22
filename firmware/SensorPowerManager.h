#ifndef SENSOR_POWER_MANAGER_H
#define SENSOR_POWER_MANAGER_H

#include <Arduino.h>
#include "Occupancy.h"

// Initialize the sensor power manager.
void initSensorPowerManager();

// Call this continuously from loop().
void updateSensorPowerManager();

// Force sensors ON immediately.
void requestSensorsOn();

// Force sensors OFF when allowed.
void requestSensorsOff();

// Returns true when TOF1, TOF2 and MPU are considered active.
bool areSensorsActive();

// Returns the latest occupancy result determined
// during the 40-second idle sensor cycle.
OccupancyStatus getLatestIdleOccupancy();

#endif
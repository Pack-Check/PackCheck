#ifndef MPUMANAGER_H
#define MPUMANAGER_H

#include <Arduino.h>

bool initMPU();


// Power management
bool sleepMPU();
bool wakeMPU();

float getPitch();
float getRoll();
float getAccelX();
float getAccelY();
float getAccelZ();
#endif
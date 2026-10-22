#ifndef DISPLAY_POWER_MANAGER_H
#define DISPLAY_POWER_MANAGER_H

#include <Arduino.h>

void initDisplayPowerManager();

void displayPowerOn();
void displayPowerOff();

bool isDisplayPowered();

void notifyDisplayActivity();
void resetDisplayIdleTimer();

void updateDisplayPowerManager(bool allowIdleTimeout);

void initDisplayWakeButton();
void handleDisplayWakeButton();

#endif
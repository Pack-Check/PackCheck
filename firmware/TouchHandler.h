#ifndef TOUCHHANDLER_H
#define TOUCHHANDLER_H

#include <Arduino.h>

void handleTouchInput(uint16_t vpAddress, uint16_t value);

void handleCompleteTaskTouch();
void handleReturnHomeTouch();

#endif
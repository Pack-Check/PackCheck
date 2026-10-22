#ifndef BUTTONS_H
#define BUTTONS_H

#include <Arduino.h>

#define CALIBRATION_PAGE_BUTTON 5
#define CALIBRATION_BUTTON 4
#define ACCEPT_REQUEST_BUTTON 16
void initCalibrationPageButton();
void handleCalibrationPageButton();

bool isCalibrationPageOpen();
void setCalibrationPageOpen(bool state);

void initCalibrationButton();
void handleCalibrationButton();

void initAcceptRequestButton();
void handleAcceptRequestButton();


#endif
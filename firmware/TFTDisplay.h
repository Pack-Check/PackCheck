#ifndef TFT_DISPLAY_H
#define TFT_DISPLAY_H

#include <Arduino.h>

void initTFT();

void showTFTBootPage();

void showTFTHomePage(
    int floor,
    bool occupied,
    int battery,
    bool wifiConnected
);

void showTFTCalibrationPage();

void updateTFTCalibrationPage();

void showTFTPositionChangedPage();

void showTFTNewRequestPage();

void showTFTActiveTaskPage();

void showTFTCompletedPage();

#endif
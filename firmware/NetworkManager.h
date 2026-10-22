#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <Arduino.h>

void initWiFi();

void checkWiFi();

bool isWiFiConnected();
String getSavedSSID();

#endif
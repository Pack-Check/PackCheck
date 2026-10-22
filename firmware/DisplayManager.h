#ifndef DISPLAYMANAGER_H
#define DISPLAYMANAGER_H

#include <Arduino.h>

void showBootPage();

void showOfflinePage();

void showOnlinePage();

void showRequestPage();

void showActiveTaskPage();

void showCompletedPage();

void showDiagnosticPage();

void updateHomeData();

void updateDiagnosticData();

void showCurrentHomePage();

#endif
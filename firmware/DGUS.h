#ifndef DGUS_H
#define DGUS_H

#include <Arduino.h>
#include "Config.h"

extern uint8_t currentPage;

void initDGUS();

void processDGUS();

void jumpToPage(uint16_t pageID);

void sendTextToVP(uint16_t vp, const String &text, uint8_t fieldLength);

void sendNumberToVP(uint16_t vp, uint16_t value);

#endif
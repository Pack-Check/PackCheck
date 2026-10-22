#ifndef TOF_SENSOR_H
#define TOF_SENSOR_H

bool initTOFSensors();

int readTOF1();
int readTOF2();

int getLastTOF1();
int getLastTOF2();
// Sensor power management
bool sleepTOFSensors();
bool wakeTOFSensors();

#endif

// #ifndef TOF_SENSOR_H
// #define TOF_SENSOR_H

// bool initTOFSensors();

// int readTOF1();
// int readTOF2();
// #endif
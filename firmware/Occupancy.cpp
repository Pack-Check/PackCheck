#include "Occupancy.h"
#include "Calibration.h"
#include "TOFSensor.h"
#include "Config.h"

static OccupancyStatus currentStatus = CART_EMPTY;

static bool candidateOccupied = false;
static unsigned long candidateSince = 0;

const unsigned long OCCUPANCY_STABILITY_TIME = 1500;

bool initOccupancy()
{
    return true;
}

void resetOccupancyFilter()
{
    currentStatus = CART_EMPTY;

    candidateOccupied = false;
    candidateSince = millis();

    Serial.println("OCCUPANCY: FILTER RESET.");
}

OccupancyStatus getOccupancyStatus()
{
    CalibrationData calibration = getCalibration();

    if (!calibration.calibrated)
    {
        return CART_EMPTY;
    }

    int currentFar = readTOF1();
    int currentNear = readTOF2();

    bool farValid  = (currentFar  > 0);
    bool nearValid = (currentNear > 0);

    // Neither sensor has a valid reading -> keep current state
    if (!farValid && !nearValid)
    {
        return currentStatus;
    }

    // Luggage makes the distance SHORTER. Only a drop counts;
    // readings drifting farther away are noise and are ignored.
    int farDifference  = farValid  ? (calibration.tof1 - currentFar)  : 0;
    int nearDifference = nearValid ? (calibration.tof2 - currentNear) : 0;

    // Each sensor is judged on its own: one blind sensor
    // no longer blocks the other from detecting luggage.
    bool occupied =
        (farValid  && farDifference  >= TOF_FAR_OCCUPIED_THRESHOLD) ||
        (nearValid && nearDifference >= TOF_NEAR_OCCUPIED_THRESHOLD);

    Serial.print("OCC | far ");
    Serial.print(currentFar);
    Serial.print(" (cal ");
    Serial.print(calibration.tof1);
    Serial.print(", diff ");
    Serial.print(farValid ? farDifference : -1);
    Serial.print(") | near ");
    Serial.print(currentNear);
    Serial.print(" (cal ");
    Serial.print(calibration.tof2);
    Serial.print(", diff ");
    Serial.print(nearValid ? nearDifference : -1);
    Serial.print(") | raw ");
    Serial.println(occupied ? "OCCUPIED" : "EMPTY");

    // Raw occupancy state changed.
    // Start/restart the stability timer.
    if (occupied != candidateOccupied)
    {
        candidateOccupied = occupied;
        candidateSince = millis();

        Serial.print("OCCUPANCY: Candidate changed to ");

        if (candidateOccupied)
        {
            Serial.println("OCCUPIED");
        }
        else
        {
            Serial.println("EMPTY");
        }

        return currentStatus;
    }

    // Candidate state has remained unchanged for 6 seconds.
    if (millis() - candidateSince >= OCCUPANCY_STABILITY_TIME)
    {
        if (candidateOccupied)
        {
            currentStatus = CART_OCCUPIED;
        }
        else
        {
            currentStatus = CART_EMPTY;
        }
    }

    return currentStatus;
}










// #include "Occupancy.h"
// #include "Calibration.h"
// #include "TOFSensor.h"
// #include "Config.h"

// static OccupancyStatus currentStatus = CART_EMPTY;
// static uint8_t occupiedCount = 0;
// static uint8_t emptyCount = 0;

// bool initOccupancy()
// {
//     return true;
// }

// void resetOccupancyFilter()
// {
//     currentStatus = CART_EMPTY;
//     occupiedCount = 0;
//     emptyCount = 0;

//     Serial.println("OCCUPANCY: FILTER RESET.");
// }

// OccupancyStatus getOccupancyStatus()
// {


//     CalibrationData calibration = getCalibration();

//     if (!calibration.calibrated)
//     {
//         return CART_EMPTY;
//     }

//     int currentFar = readTOF1();
//     int currentNear = readTOF2();

//     int farDifference = abs(currentFar - calibration.tof1);
//     int nearDifference = abs(currentNear - calibration.tof2);

//     bool occupied =
//         (farDifference >= TOF_FAR_OCCUPIED_THRESHOLD) ||
//         (nearDifference >= TOF_NEAR_OCCUPIED_THRESHOLD);

//     if (occupied)
//     {
//         occupiedCount++;
//         emptyCount = 0;

//         if (occupiedCount >= 3)
//         {
//             currentStatus = CART_OCCUPIED;
//             occupiedCount = 3;
//         }
//     }
//     else
//     {
//         emptyCount++;
//         occupiedCount = 0;

//         if (emptyCount >= 3)
//         {
//             currentStatus = CART_EMPTY;
//             emptyCount = 3;
//         }
//     }

//     return currentStatus;
// }
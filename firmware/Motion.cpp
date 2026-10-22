#include "Motion.h"
#include "MPUManager.h"
#include "Config.h"
#include <math.h>

static MotionStatus currentStatus = CART_STATIONARY;

// Baseline acceleration magnitude
static float previousMagnitude = 0.0;

// Motion threshold (m/s²)


bool initMotion()
{
    float ax = getAccelX();
    float ay = getAccelY();
    float az = getAccelZ();

    previousMagnitude = sqrt(ax * ax + ay * ay + az * az);

    currentStatus = CART_STATIONARY;

    return true;
}

MotionStatus getMotionStatus()
{
    float ax = getAccelX();
    float ay = getAccelY();
    float az = getAccelZ();

    float magnitude = sqrt(ax * ax + ay * ay + az * az);

    float delta = fabs(magnitude - previousMagnitude);

    if (delta > MOTION_THRESHOLD)
    {
        currentStatus = CART_MOVING;
    }
    else
    {
        currentStatus = CART_STATIONARY;
    }

    previousMagnitude = magnitude;

    return currentStatus;
}
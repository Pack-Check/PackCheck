#ifndef MOTION_H
#define MOTION_H

enum MotionStatus
{
    CART_STATIONARY,
    CART_MOVING
};

bool initMotion();

MotionStatus getMotionStatus();

#endif
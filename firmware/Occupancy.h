#ifndef OCCUPANCY_H
#define OCCUPANCY_H

enum OccupancyStatus
{
    CART_EMPTY,
    CART_OCCUPIED
};

bool initOccupancy();

OccupancyStatus getOccupancyStatus();
void resetOccupancyFilter();
#endif
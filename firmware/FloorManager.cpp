#include "FloorManager.h"

static int currentFloor = 0;

bool initFloorManager()
{
    currentFloor = 0;
    return true;
}

void setCurrentFloor(int floor)
{
    currentFloor = floor;
}

int getCurrentFloor()
{
    return currentFloor;
}
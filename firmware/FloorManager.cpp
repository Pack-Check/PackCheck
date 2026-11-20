#include "FloorManager.h"

static int currentFloor = 0;

void setCurrentFloor(int floor)
{
    currentFloor = floor;
}

int getCurrentFloor()
{
    return currentFloor;
}
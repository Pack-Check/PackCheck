#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include "Occupancy.h"
#include "Motion.h"
#include <Arduino.h>

enum TaskStatus
{
    TASK_IDLE,
    TASK_WAITING_FOR_ACCEPT,
    TASK_WAITING,
    TASK_IN_PROGRESS,
    TASK_CART_REACHED_GUEST,
    TASK_COMPLETED
};

struct TaskData
{
    int requestedFloor;
    String requestedRoom;
    String taskType;
};

bool initTaskManager();

TaskStatus updateTaskStatus(
    OccupancyStatus occupancy,
    MotionStatus motion);

bool assignTask(const TaskData& task);
bool acceptTask();
void resetTask();

TaskStatus getTaskStatus();
const TaskData& getTaskData();

#endif
#include "TaskManager.h"

static TaskStatus currentTask = TASK_IDLE;

static TaskData currentTaskData =
{
    0,
    "",
    ""
};

bool initTaskManager()
{
    currentTask = TASK_IDLE;

    currentTaskData.requestedFloor = 0;
    currentTaskData.requestedRoom = "";

    return true;
}

TaskStatus updateTaskStatus(
    OccupancyStatus occupancy,
    MotionStatus motion)
{
    switch (currentTask)
    {
        case TASK_IDLE:
            break;

        case TASK_WAITING_FOR_ACCEPT:
            break;

        case TASK_WAITING:

            // Occupancy takes priority.
            if (occupancy == CART_OCCUPIED)
            {
                currentTask = TASK_CART_REACHED_GUEST;
            }
            // Otherwise, movement starts the task.
            else if (motion == CART_MOVING)
            {
                currentTask = TASK_IN_PROGRESS;
            }

            break;

        case TASK_IN_PROGRESS:
            if (occupancy == CART_OCCUPIED)
            {
                currentTask = TASK_CART_REACHED_GUEST;
            }
            break;

        case TASK_CART_REACHED_GUEST:
            if (occupancy == CART_EMPTY)
            {
                currentTask = TASK_COMPLETED;
            }
            break;

        case TASK_COMPLETED:
            break;
    }

    return currentTask;
}

bool assignTask(const TaskData& task)
{
    if (currentTask != TASK_IDLE)
        return false;

    currentTaskData = task;

    currentTask = TASK_WAITING_FOR_ACCEPT;

    return true;
}

bool acceptTask()
{
    if (currentTask != TASK_WAITING_FOR_ACCEPT)
        return false;

    currentTask = TASK_WAITING;

    return true;
}

void resetTask()
{
    currentTask = TASK_IDLE;

    currentTaskData.requestedFloor = 0;
    currentTaskData.requestedRoom = "";
    currentTaskData.taskType = "";
}

TaskStatus getTaskStatus()
{
    return currentTask;
}

const TaskData& getTaskData()
{
    return currentTaskData;
}


// #include "TaskManager.h"

// static TaskStatus currentTask = TASK_IDLE;

// bool initTaskManager()
// {
//     currentTask = TASK_IDLE;
//     return true;
// }

// TaskStatus updateTaskStatus(
//     OccupancyStatus occupancy,
//     MotionStatus motion)
// {
//     switch (currentTask)
//     {
//         case TASK_IDLE:
//             // Waiting for an MQTT task assignment.
//             break;

//         case TASK_WAITING_FOR_ACCEPT:
//             // Waiting for the porter to accept the task.
//             break;

//         case TASK_WAITING:
//             if (motion == CART_MOVING)
//             {
//                 currentTask = TASK_IN_PROGRESS;
//             }
//             break;

//         case TASK_IN_PROGRESS:
//             if (occupancy == CART_OCCUPIED)
//             {
//                 currentTask = TASK_CART_REACHED_GUEST;
//             }
//             break;

//         case TASK_CART_REACHED_GUEST:
//             if (occupancy == CART_EMPTY)
//             {
//                 currentTask = TASK_COMPLETED;
//             }
//             break;

//         case TASK_COMPLETED:
//             // Waiting to be reset.
//             break;
//     }

//     return currentTask;
// }

// bool assignTask()
// {
//     if (currentTask != TASK_IDLE)
//         return false;

//     currentTask = TASK_WAITING_FOR_ACCEPT;
//     return true;
// }

// bool acceptTask()
// {
//     if (currentTask != TASK_WAITING_FOR_ACCEPT)
//         return false;

//     currentTask = TASK_WAITING;
//     return true;
// }

// void resetTask()
// {
//     currentTask = TASK_IDLE;
// }

// TaskStatus getTaskStatus()
// {
//     return currentTask;
// }

































































// // #include "TaskManager.h"

// // static TaskStatus currentTask = TASK_IDLE;

// // bool initTaskManager()
// // {
// //     currentTask = TASK_IDLE;
// //     return true;
// // }

// // TaskStatus updateTaskStatus(
// //     OccupancyStatus occupancy,
// //     MotionStatus motion)
// // {
// //     switch (currentTask)
// //     {
// //         case TASK_IDLE:
// //             // Waiting for an MQTT task assignment.
// //             break;

// //         case TASK_WAITING_FOR_ACCEPT:
// //             // Waiting for the porter to accept the task.
// //             break;

// //         case TASK_WAITING:
// //             if (motion == MOTION_MOVING)
// //             {
// //                 currentTask = TASK_IN_PROGRESS;
// //             }
// //             break;

// //         case TASK_IN_PROGRESS:
// //             if (occupancy == CART_OCCUPIED)
// //             {
// //                 currentTask = TASK_CART_REACHED_GUEST;
// //             }
// //             break;

// //         case TASK_CART_REACHED_GUEST:
// //             if (occupancy == CART_EMPTY)
// //             {
// //                 currentTask = TASK_COMPLETED;
// //             }
// //             break;

// //         case TASK_COMPLETED:
// //             // Stay here until the workflow is reset.
// //             break;
// //     }

// //     return currentTask;
// // }
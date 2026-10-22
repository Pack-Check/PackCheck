#include "DisplayManager.h"
#include "DGUS.h"
#include "Config.h"
#include "FloorManager.h"
#include "DummyData.h"
#include "TOFSensor.h"
#include "MPUManager.h"
#include "Calibration.h"
#include "TaskManager.h"
#include "SensorPowerManager.h"
#include "BatteryManager.h"
#include "TFTDisplay.h"
#include <WiFi.h>


void showBootPage()
{
    jumpToPage(PAGE_BOOT);

}

void showOfflinePage()
{
    jumpToPage(PAGE_HOME_OFFLINE);

    updateHomeData();

    int currentFloor = getCurrentFloor();

    if (currentFloor < 0)
        currentFloor = 0;

    int battery = getBatteryPercentage();

    OccupancyStatus occupancy = getLatestIdleOccupancy();

    showTFTHomePage(
        currentFloor,
        occupancy == CART_OCCUPIED,
        battery,
        false
    );
}

void showOnlinePage()
{
    jumpToPage(PAGE_HOME_ONLINE);

    updateHomeData();

    int currentFloor = getCurrentFloor();

    if (currentFloor < 0)
        currentFloor = 0;

    int battery = getBatteryPercentage();

    OccupancyStatus occupancy = getLatestIdleOccupancy();

    showTFTHomePage(
        currentFloor,
        occupancy == CART_OCCUPIED,
        battery,
        true
    );
}

void showRequestPage()
{
    jumpToPage(PAGE_NEW_REQUEST);
    showTFTNewRequestPage();
}
// void showRequestPage()
// {
//     jumpToPage(PAGE_NEW_REQUEST);
// }

void showActiveTaskPage()
{
    jumpToPage(PAGE_ACTIVE_TASK);

    const TaskData& task = getTaskData();

    sendTextToVP(
        VP_DESCRIPTION,
        task.taskType +
        "\r\nFloor: " + String(task.requestedFloor) +
        "  Room: " + task.requestedRoom,
        30
    );
    showTFTActiveTaskPage();
}

void showCompletedPage()
{
    jumpToPage(PAGE_COMPLETED);
    showTFTCompletedPage();
}

void showDiagnosticPage()
{
    jumpToPage(PAGE_DIAGNOSTIC);

    updateDiagnosticData();
}

// void updateHomeData()
// {
//     sendTextToVP(VP_FLOOR, dummyFloor,10);

//     sendTextToVP(VP_BATTERY, dummyBattery,6);

//     sendTextToVP(VP_CART_ID, dummyCartID,16);

//     sendTextToVP(VP_STATUS, dummyStatus,20);
// }
void updateHomeData()
{
    int currentFloor = getCurrentFloor();

    if (currentFloor > 0)
    {
        sendTextToVP(
            VP_FLOOR,
            "Floor " + String(currentFloor),
            10
        );
    }
    else
    {
        sendTextToVP(
            VP_FLOOR,
            "Unknown",
            10
        );
    }
    sendTextToVP(
    VP_BATTERY,
    String(getBatteryPercentage()) + "%",6);
    sendTextToVP(VP_CART_ID, CART_ID, 16);
    OccupancyStatus occupancy = getLatestIdleOccupancy();

    if (occupancy == CART_OCCUPIED)
    {
        sendTextToVP(VP_STATUS, "Occupied", 20);
    }
    else
    {
        sendTextToVP(VP_STATUS, "Empty", 20);
    }
}
void updateDiagnosticData()
{
    // Static diagnostic information
    sendTextToVP(VP_CART_ID, dummyCartID, 16);

    // Real-time sensor readings
    int distance1 = readTOF1();
    int distance2 = readTOF2();
    float pitch = getPitch();

    sendTextToVP(VP_TOF1, String(distance1) + " mm", 15);
    sendTextToVP(VP_TOF2, String(distance2) + " mm", 15);
    sendTextToVP(VP_MPU6050, String(pitch, 2) + " deg", 20);

    // Calibration/configuration status
    CalibrationData calibration = getCalibration();

    if (calibration.calibrated)
    {
        sendTextToVP(VP_CONFIG_STATUS, "Configured", 10);
    }
    else
    {
        sendTextToVP(VP_CONFIG_STATUS, "Not Configured", 10);
    }
}

void showCurrentHomePage()
{
    bool wifiConnected = (WiFi.status() == WL_CONNECTED);

    int currentFloor = getCurrentFloor();
    int battery = getBatteryPercentage();

    OccupancyStatus occupancy = getLatestIdleOccupancy();

    showTFTHomePage(
        currentFloor,
        occupancy == CART_OCCUPIED,
        battery,
        wifiConnected
    );
}
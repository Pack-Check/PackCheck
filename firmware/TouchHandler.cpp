#include "TouchHandler.h"
#include "Config.h"
#include "DGUS.h"
#include "DisplayManager.h"
#include <WiFi.h>
#include "TaskManager.h"
#include "Calibration.h"
#include "DisplayPowerManager.h"
#include "Buzzer.h"
void handleTouchInput(uint16_t vpAddress, uint16_t value)
{
    if (value != KEY_PRESSED)
        return;
    notifyDisplayActivity();

    Serial.printf("Touch VP: 0x%04X\n", vpAddress);

    switch (vpAddress)
    {
        case VP_DIAGNOSTIC_ALERT:

            jumpToPage(PAGE_DIAGNOSTIC);
            showDiagnosticPage();
            break;
            
        case VP_PACKCHECK:
            
            jumpToPage(PAGE_DIAGNOSTIC);
            showDiagnosticPage();
            break;

    case VP_ACCEPT_REQUEST:

        Serial.println("========== ACCEPT REQUEST ==========");

        Serial.println("Calling acceptTask()...");

        if (acceptTask())
        {
            Serial.println("acceptTask() SUCCESS");
            // Stop request buzzer immediately after acceptance.
            stopBuzzer();

            Serial.println("BUZZER: STOPPED AFTER TASK ACCEPT.");
            Serial.println("Calling jumpToPage(PAGE_ACTIVE_TASK)...");

            jumpToPage(PAGE_ACTIVE_TASK);

            Serial.println("jumpToPage() returned.");
            Serial.println("Calling showActiveTaskPage()...");

            showActiveTaskPage();

            Serial.println("showActiveTaskPage() returned.");
        }
        else
        {
            Serial.println("acceptTask() FAILED");
        }

        break;

        case VP_COMPLETE_TASK:
            handleCompleteTaskTouch();
            break;

        case VP_RETURN_HOME:
            handleReturnHomeTouch();
            break;

        case VP_CONFIGURE_SENSOR:

            if (calibrateSensors())
            {
                sendTextToVP(VP_CONFIG_STATUS, "OK", 10);
            }
            else
            {
                sendTextToVP(VP_CONFIG_STATUS, "Failed", 10);
            }

            break;

        case VP_CLOSE:

            {
                TaskStatus taskStatus = getTaskStatus();

                Serial.printf("CLOSE: Current task status = %d\n", taskStatus);

                if (taskStatus == TASK_WAITING_FOR_ACCEPT)
                {
                    Serial.println("CLOSE: Returning to REQUEST page.");

                    showRequestPage();
                }
                else if (taskStatus == TASK_WAITING ||
                        taskStatus == TASK_IN_PROGRESS)
                {
                    Serial.println("CLOSE: Returning to ACTIVE TASK page.");

                    jumpToPage(PAGE_ACTIVE_TASK);
                    showActiveTaskPage();
                }
                else
                {
                    Serial.println("CLOSE: No active task. Returning to HOME.");

                    if (WiFi.status() == WL_CONNECTED)
                    {
                        jumpToPage(PAGE_HOME_ONLINE);
                        showOnlinePage();
                    }
                    else
                    {
                        jumpToPage(PAGE_HOME_OFFLINE);
                        showOfflinePage();
                    }
                }
            }

            break;

        default:
            break;
    }
}
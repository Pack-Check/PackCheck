#include "Buttons.h"
#include "TFTDisplay.h"
#include "Calibration.h"
#include "DisplayManager.h"
#include "TouchHandler.h"
#include "TaskManager.h"
#include "Buzzer.h"
#include "DGUS.h"
#include "DisplayPowerManager.h"
#include "SensorPowerManager.h"
static bool calibrationPageOpen = false;

static bool buttonLastState = HIGH;
static unsigned long buttonPressStart = 0;

static const unsigned long HOLD_TIME_MS = 2000;
static bool calibrationButtonLastState = HIGH;
static bool acceptButtonLastState = HIGH;

void initCalibrationPageButton()
{
    pinMode(CALIBRATION_PAGE_BUTTON, INPUT_PULLUP);

    buttonLastState = digitalRead(CALIBRATION_PAGE_BUTTON);
    buttonPressStart = 0;
}

void initCalibrationButton()
{
    pinMode(CALIBRATION_BUTTON, INPUT_PULLUP);

    calibrationButtonLastState =
        digitalRead(CALIBRATION_BUTTON);
}

void initAcceptRequestButton()
{
    pinMode(ACCEPT_REQUEST_BUTTON, INPUT_PULLUP);
    acceptButtonLastState = digitalRead(ACCEPT_REQUEST_BUTTON);
}

bool isCalibrationPageOpen()
{
    return calibrationPageOpen;
}

void setCalibrationPageOpen(bool state)
{
    calibrationPageOpen = state;
}


void handleCalibrationPageButton()
{
    bool currentState =
        digitalRead(CALIBRATION_PAGE_BUTTON);

    // Button pressed.
    if (buttonLastState == HIGH &&
        currentState == LOW)
    {
        buttonPressStart = millis();
    }

    // Button released.
    if (buttonLastState == LOW &&
        currentState == HIGH)
    {
        unsigned long pressDuration =
            millis() - buttonPressStart;

        // Hold for 2 seconds -> OPEN.
        if (pressDuration >= HOLD_TIME_MS)
        {
            if (!calibrationPageOpen)
            {
                // Ensure display is powered.
                displayPowerOn();

                // Reset the inactivity timer.
                resetDisplayIdleTimer();

                // Open calibration page.
                calibrationPageOpen = true;

                showTFTCalibrationPage();

                Serial.println(
                    "CALIBRATION PAGE OPENED."
                );
            }
        }
        // Short press -> CLOSE.
        else
        {
            if (calibrationPageOpen)
            {
                calibrationPageOpen = false;

                showCurrentHomePage();

                resetDisplayIdleTimer();

                Serial.println(
                    "CALIBRATION PAGE CLOSED."
                );
            }
        }

        buttonPressStart = 0;
    }

    buttonLastState = currentState;
}
// void handleCalibrationPageButton()
// {
//     bool currentState =
//         digitalRead(CALIBRATION_PAGE_BUTTON);
//     Serial.print("GPIO5 = ");
//     Serial.println(digitalRead(CALIBRATION_PAGE_BUTTON));
//     // Button pressed
//     if (buttonLastState == HIGH && currentState == LOW)
//     {
//         buttonPressStart = millis();
//     }

//     // Button released
//     if (buttonLastState == LOW && currentState == HIGH)
//     {
//         unsigned long pressDuration =
//             millis() - buttonPressStart;

//         // Hold for 2 seconds -> OPEN
//         if (pressDuration >= HOLD_TIME_MS)
//         {
//             if (!calibrationPageOpen)
//             {
//                 calibrationPageOpen = true;

//                 showTFTCalibrationPage();
//             }
//         }
//         // Short press -> CLOSE
//         else
//         {
//             if (calibrationPageOpen)
//             {
//                 calibrationPageOpen = false;

//                 showCurrentHomePage();
//             }
//         }

//         buttonPressStart = 0;
//     }

//     buttonLastState = currentState;
// }


void handleCalibrationButton()
{
    bool currentState =
        digitalRead(CALIBRATION_BUTTON);

    // Detect button press.
    if (calibrationButtonLastState == HIGH &&
        currentState == LOW)
    {
        if (calibrationPageOpen)
        {
            Serial.println(
                "CALIBRATION BUTTON PRESSED."
            );

            // Keep display awake.
            displayPowerOn();
            resetDisplayIdleTimer();

            // Ensure sensors are awake.
            requestSensorsOn();

            // Allow sensor measurements to stabilize.
            delay(250);

            bool success = calibrateSensors();

            if (success)
            {
                Serial.println(
                    "CALIBRATION SUCCESSFUL."
                );
            }
            else
            {
                Serial.println(
                    "CALIBRATION FAILED."
                );
            }

            // Refresh calibration display.
            updateTFTCalibrationPage();

            resetDisplayIdleTimer();
        }
        else
        {
            Serial.println(
                "Calibration ignored: page is closed."
            );
        }
    }

    calibrationButtonLastState = currentState;
}
// void handleCalibrationButton()
// {
//     bool currentState =
//         digitalRead(CALIBRATION_BUTTON);

//     // Button pressed
//     if (calibrationButtonLastState == HIGH &&
//         currentState == LOW)
//     {
//         if (calibrationPageOpen)
//         {
//             Serial.println("Calibration button pressed.");
//             calibrateSensors();
//         }
//     }

//     calibrationButtonLastState = currentState;
// }

void handleAcceptRequestButton()
{
    bool currentState = digitalRead(ACCEPT_REQUEST_BUTTON);

    if (acceptButtonLastState == HIGH &&
        currentState == LOW)
    {
        Serial.println("GPIO16 button pressed.");

        TaskStatus taskStatus = getTaskStatus();

        if (taskStatus == TASK_WAITING_FOR_ACCEPT)
        {
            Serial.println("GPIO16: ACCEPT REQUEST");

            if (acceptTask())
            {
                Serial.println("GPIO16: ACCEPT SUCCESS");

                stopBuzzer();

                jumpToPage(PAGE_ACTIVE_TASK);
                showActiveTaskPage();
            }
            else
            {
                Serial.println("GPIO16: ACCEPT FAILED");
            }
        }
        else if (taskStatus == TASK_WAITING ||
                taskStatus == TASK_IN_PROGRESS ||
                taskStatus == TASK_CART_REACHED_GUEST ||
                taskStatus == TASK_COMPLETED)
        {
            Serial.println("GPIO16: COMPLETE TASK");

            handleCompleteTaskTouch();
        }
        else
        {
            Serial.println("GPIO16: No button action for current task state.");
        }
    }

    acceptButtonLastState = currentState;
}
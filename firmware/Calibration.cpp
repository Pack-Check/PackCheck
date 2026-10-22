#include "Calibration.h"
#include "TOFSensor.h"
#include "Config.h"
#include "MPUManager.h"
#include <Preferences.h>
static Preferences preferences;
static CalibrationData calibration =
{
    0,
    0,
    0.0f,
    0.0f,
    false
};

static void saveCalibration()
{
    preferences.begin("packcheck", false);

    preferences.putInt("tof1", calibration.tof1);
    preferences.putInt("tof2", calibration.tof2);
    preferences.putFloat("pitch", calibration.pitch);
    preferences.putFloat("roll", calibration.roll);
    preferences.putBool("valid", calibration.calibrated);

    preferences.end();

    Serial.println("Calibration saved to NVS.");
}

static void loadCalibration()
{
    preferences.begin("packcheck", true);

    calibration.tof1 = preferences.getInt("tof1", 0);
    calibration.tof2 = preferences.getInt("tof2", 0);
    calibration.pitch = preferences.getFloat("pitch", 0.0f);
    calibration.roll = preferences.getFloat("roll", 0.0f);
    calibration.calibrated = preferences.getBool("valid", false);

    preferences.end();

    if (calibration.calibrated)
    {
        Serial.println("Calibration loaded from NVS.");
    }
    else
    {
        Serial.println("No saved calibration found.");
    }
}

static void invalidateCalibration()
{
    calibration.calibrated = false;
    saveCalibration();
}

bool validateCalibration()
{
    if (!calibration.calibrated)
    {
        Serial.println("No calibration available.");
        return false;
    }

    float currentPitch = getPitch();
    float currentRoll = getRoll();

    float pitchDifference = fabs(currentPitch - calibration.pitch);
    float rollDifference  = fabs(currentRoll - calibration.roll);
    
    if (pitchDifference > TILT_TOLERANCE_DEGREES ||
        rollDifference > TILT_TOLERANCE_DEGREES)
    {
        invalidateCalibration();
        Serial.println("Calibration INVALID.");
        Serial.println("Recalibration required.");

        return false;
    }

    Serial.println("Calibration VALID.");

    return true;
}
bool calibrateSensors()
{
    long tof1Sum = 0;
    long tof2Sum = 0;

    float pitchSum = 0.0f;
    float rollSum = 0.0f;

    int validSamples = 0;
    int attempts = 0;

    const int MAX_ATTEMPTS =
        TOF_CALIBRATION_SAMPLES * 5;

    Serial.println();
    Serial.println("==============================");
    Serial.println("CALIBRATION STARTED");
    Serial.println("Keep the cart stationary.");
    Serial.println("==============================");

    while (validSamples < TOF_CALIBRATION_SAMPLES &&
           attempts < MAX_ATTEMPTS)
    {
        attempts++;

        int distance1 = readTOF1();
        int distance2 = readTOF2();

        // Reject invalid measurements.
        if (distance1 <= 0 ||
            distance2 <= 0 ||
            distance1 == 65535 ||
            distance2 == 65535)
        {
            delay(10);
            continue;
        }

        float pitch = getPitch();
        float roll = getRoll();

        tof1Sum += distance1;
        tof2Sum += distance2;

        pitchSum += pitch;
        rollSum += roll;

        validSamples++;

        delay(10);
    }

    // Do not save an incomplete calibration.
    if (validSamples < TOF_CALIBRATION_SAMPLES)
    {
        Serial.println(
            "CALIBRATION FAILED: Insufficient valid readings."
        );

        Serial.print("Valid samples: ");
        Serial.println(validSamples);

        return false;
    }

    // Calculate the new values.
    int newTOF1 =
        tof1Sum / validSamples;

    int newTOF2 =
        tof2Sum / validSamples;

    float newPitch =
        pitchSum / validSamples;

    float newRoll =
        rollSum / validSamples;

    // Basic sanity checks.
    if (newTOF1 <= 0 ||
        newTOF2 <= 0 ||
        newTOF1 == 65535 ||
        newTOF2 == 65535)
    {
        Serial.println(
            "CALIBRATION FAILED: Invalid average."
        );

        return false;
    }

    // Update calibration only after success.
    calibration.tof1 = newTOF1;
    calibration.tof2 = newTOF2;

    calibration.pitch = newPitch;
    calibration.roll = newRoll;

    calibration.calibrated = true;

    saveCalibration();

    Serial.println();
    Serial.println("CALIBRATION COMPLETE");

    Serial.print("TOF1: ");
    Serial.print(calibration.tof1);
    Serial.println(" mm");

    Serial.print("TOF2: ");
    Serial.print(calibration.tof2);
    Serial.println(" mm");

    Serial.print("Pitch: ");
    Serial.println(calibration.pitch, 2);

    Serial.print("Roll: ");
    Serial.println(calibration.roll, 2);

    Serial.println("==============================");

    return true;
}
bool initCalibration()
{
    loadCalibration();

    return validateCalibration();
}

// bool calibrateSensors()
// {
    

//     long tof1Sum = 0;
//     long tof2Sum = 0;

//     float pitchSum = 0.0f;
//     float rollSum = 0.0f;

//     Serial.println();
//     Serial.println("================================");
//     Serial.println("Calibrating...");
//     Serial.println("Keep the cart stationary.");
//     Serial.println("================================");

//     for (int i = 0; i < TOF_CALIBRATION_SAMPLES; i++)
//     {
//         tof1Sum += readTOF1();
//         tof2Sum += readTOF2();

//         pitchSum += getPitch();
//         rollSum += getRoll();

//         delay(5);
//     }

//     calibration.tof1 = tof1Sum / TOF_CALIBRATION_SAMPLES;
//     calibration.tof2 = tof2Sum / TOF_CALIBRATION_SAMPLES;

//     calibration.pitch = pitchSum / TOF_CALIBRATION_SAMPLES;
//     calibration.roll = rollSum / TOF_CALIBRATION_SAMPLES;

//     calibration.calibrated = true;
//     saveCalibration();
//     Serial.println();
//     Serial.println("Calibration Complete");

//     Serial.print("TOF1   : ");
//     Serial.println(calibration.tof1);

//     Serial.print("TOF2   : ");
//     Serial.println(calibration.tof2);

//     Serial.print("Pitch  : ");
//     Serial.println(calibration.pitch, 2);

//     Serial.print("Roll   : ");
//     Serial.println(calibration.roll, 2);

//     Serial.println("================================");

//     return true;
// }

CalibrationData getCalibration()
{
    return calibration;
}
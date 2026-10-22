#include "Buzzer.h"
#include "DisplayManager.h"

static const uint8_t BUZZER_PIN = 7;

static bool buzzerActive = false;
static uint8_t beepCount = 0;
static unsigned long stateStartTime = 0;

enum BuzzerState
{
    BUZZER_OFF,
    BUZZER_ON,
    BUZZER_BETWEEN_BEEPS,
    BUZZER_WAIT
};

static BuzzerState state = BUZZER_OFF;

static const unsigned long BEEP_DURATION_MS = 200;
static const unsigned long BETWEEN_BEEP_MS = 200;
static const unsigned long BETWEEN_PATTERN_MS = 3000;


void initBuzzer()
{
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    buzzerActive = false;
    beepCount = 0;
    state = BUZZER_OFF;

    Serial.println("BUZZER INITIALIZED.");
}


void startBuzzer()
{
    if (buzzerActive)
    {
        return;
    }

    buzzerActive = true;
    beepCount = 0;

    digitalWrite(BUZZER_PIN, HIGH);

    stateStartTime = millis();
    state = BUZZER_ON;

    Serial.println("BUZZER START.");
}


void updateBuzzer()
{
    if (!buzzerActive)
    {
        return;
    }

    unsigned long now = millis();

    switch (state)
    {
        case BUZZER_ON:

            if (now - stateStartTime >= BEEP_DURATION_MS)
            {
                digitalWrite(BUZZER_PIN, LOW);

                beepCount++;
                stateStartTime = now;

                if (beepCount < 2)
                {
                    state = BUZZER_BETWEEN_BEEPS;
                }
                else
                {
                    state = BUZZER_WAIT;
                }
            }

            break;


        case BUZZER_BETWEEN_BEEPS:

            if (now - stateStartTime >= BETWEEN_BEEP_MS)
            {
                digitalWrite(BUZZER_PIN, HIGH);

                stateStartTime = now;
                state = BUZZER_ON;
            }

            break;


        case BUZZER_WAIT:

            if (now - stateStartTime >= BETWEEN_PATTERN_MS)
            {
                beepCount = 0;

                digitalWrite(BUZZER_PIN, HIGH);

                stateStartTime = now;
                state = BUZZER_ON;
            }

            break;


        case BUZZER_OFF:
        default:
            break;
    }
}


void stopBuzzer()
{
    digitalWrite(BUZZER_PIN, LOW);

    buzzerActive = false;
    beepCount = 0;
    state = BUZZER_OFF;

    Serial.println("BUZZER OFF.");
}
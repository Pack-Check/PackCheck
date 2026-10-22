#include "DGUS.h"
#include "Config.h"
#include "TouchHandler.h"
uint8_t currentPage = PAGE_BOOT;

void initDGUS()
{
    DWIN_SERIAL.begin(
        DWIN_BAUDRATE,
        SERIAL_8N1,
        DWIN_RX_PIN,
        DWIN_TX_PIN
    );
}

void jumpToPage(uint16_t pageID)
{
    uint8_t frame[] =
    {
        0x5A,
        0xA5,
        0x07,
        0x82,
        0x00,
        0x84,
        0x5A,
        0x01,
        (uint8_t)(pageID >> 8),
        (uint8_t)(pageID)
    };

    DWIN_SERIAL.write(frame, sizeof(frame));
    DWIN_SERIAL.flush();

    currentPage = pageID;
}

void sendTextToVP(uint16_t vp, const String &text, uint8_t fieldLength)
{
    String output = text;

    if (output.length() > fieldLength)
        output = output.substring(0, fieldLength);

    while (output.length() < fieldLength)
        output += ' ';

    uint8_t header[] =
    {
        0x5A,
        0xA5,
        (uint8_t)(fieldLength + 3),
        0x82,
        (uint8_t)(vp >> 8),
        (uint8_t)(vp)
    };

    DWIN_SERIAL.write(header, sizeof(header));
    DWIN_SERIAL.write((const uint8_t *)output.c_str(), fieldLength);
    DWIN_SERIAL.flush();
}
void sendNumberToVP(uint16_t vp, uint16_t value)
{
    uint8_t frame[] =
    {
        0x5A,
        0xA5,
        0x05,
        0x82,
        (uint8_t)(vp >> 8),
        (uint8_t)(vp),
        (uint8_t)(value >> 8),
        (uint8_t)value
    };

    DWIN_SERIAL.write(frame, sizeof(frame));
    DWIN_SERIAL.flush();
}

void processDGUS()
{
    while (DWIN_SERIAL.available() >= 9)
    {
        if (DWIN_SERIAL.read() != 0x5A)
            continue;

        if (DWIN_SERIAL.read() != 0xA5)
            continue;

        uint8_t len = DWIN_SERIAL.read();

        if (DWIN_SERIAL.available() < len)
            return;

        uint8_t data[32];

        for (uint8_t i = 0; i < len; i++)
            data[i] = DWIN_SERIAL.read();

        if (data[0] != 0x83)
            continue;

        uint16_t vp =
            ((uint16_t)data[1] << 8) | data[2];

        uint16_t value =
            ((uint16_t)data[4] << 8) | data[5];

        Serial.printf("Touch VP:%04X Value:%04X\n", vp, value);

        handleTouchInput(vp, value);
    }
}
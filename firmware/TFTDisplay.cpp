#include "TFTDisplay.h"
#include "TFT_Setup.h"
#include "PackCheck_Logo.h"
#include "TOFSensor.h"
#include "Calibration.h"
#include <Arduino.h>
#include "ModeManager.h"
#include "BatteryManager.h"
#include "Occupancy.h"
#include "TaskManager.h"
// --------------------------------------------------
// Low-level SPI
// --------------------------------------------------

static void spiWrite(uint8_t data)
{
    for (int8_t i = 7; i >= 0; i--)
    {
        digitalWrite(TFT_SCLK, LOW);
        digitalWrite(TFT_MOSI, (data >> i) & 0x01);
        digitalWrite(TFT_SCLK, HIGH);
    }

    digitalWrite(TFT_SCLK, LOW);
}

static void writeCommand(uint8_t command)
{
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, LOW);
    spiWrite(command);
    digitalWrite(TFT_CS, HIGH);
}

static void writeData(uint8_t data)
{
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, HIGH);
    spiWrite(data);
    digitalWrite(TFT_CS, HIGH);
}

static void writeData16(uint16_t data)
{
    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, HIGH);

    spiWrite(data >> 8);
    spiWrite(data & 0xFF);

    digitalWrite(TFT_CS, HIGH);
}

// --------------------------------------------------
// TFT reset
// --------------------------------------------------

static void resetTFT()
{
    digitalWrite(TFT_RST, HIGH);
    delay(5);

    digitalWrite(TFT_RST, LOW);
    delay(20);

    digitalWrite(TFT_RST, HIGH);
    delay(150);
}

// --------------------------------------------------
// Set drawing window
// --------------------------------------------------

static void setWindow(
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1
)
{
    // Column address
    writeCommand(0x2A);

    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, HIGH);

    spiWrite(x0 >> 8);
    spiWrite(x0 & 0xFF);
    spiWrite(x1 >> 8);
    spiWrite(x1 & 0xFF);

    digitalWrite(TFT_CS, HIGH);

    // Page address
    writeCommand(0x2B);

    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, HIGH);

    spiWrite(y0 >> 8);
    spiWrite(y0 & 0xFF);
    spiWrite(y1 >> 8);
    spiWrite(y1 & 0xFF);

    digitalWrite(TFT_CS, HIGH);

    // Memory write
    writeCommand(0x2C);
}

// --------------------------------------------------
// Fill screen
// --------------------------------------------------

static void fillScreen(uint16_t color)
{
    setWindow(
        0,
        0,
        TFT_WIDTH - 1,
        TFT_HEIGHT - 1
    );

    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, HIGH);

    uint32_t pixels =
        (uint32_t)TFT_WIDTH * TFT_HEIGHT;

    for (uint32_t i = 0; i < pixels; i++)
    {
        spiWrite(color >> 8);
        spiWrite(color & 0xFF);
    }

    digitalWrite(TFT_CS, HIGH);
}

// --------------------------------------------------
// Draw pixel
// --------------------------------------------------

static void drawPixel(
    uint16_t x,
    uint16_t y,
    uint16_t color
)
{
    if (x >= TFT_WIDTH || y >= TFT_HEIGHT)
        return;

    setWindow(x, y, x, y);
    writeData16(color);
}

// --------------------------------------------------
// Fill rectangle
// --------------------------------------------------

static void fillRect(
    uint16_t x,
    uint16_t y,
    uint16_t width,
    uint16_t height,
    uint16_t color
)
{
    if (x >= TFT_WIDTH || y >= TFT_HEIGHT)
        return;

    uint16_t x1 = x + width - 1;
    uint16_t y1 = y + height - 1;

    if (x1 >= TFT_WIDTH)
        x1 = TFT_WIDTH - 1;

    if (y1 >= TFT_HEIGHT)
        y1 = TFT_HEIGHT - 1;

    setWindow(x, y, x1, y1);

    digitalWrite(TFT_CS, LOW);
    digitalWrite(TFT_DC, HIGH);

    uint32_t pixels =
        (uint32_t)(x1 - x + 1) *
        (uint32_t)(y1 - y + 1);

    for (uint32_t i = 0; i < pixels; i++)
    {
        spiWrite(color >> 8);
        spiWrite(color & 0xFF);
    }

    digitalWrite(TFT_CS, HIGH);
}

// --------------------------------------------------
// ILI9341 initialization
// --------------------------------------------------

static void initILI9341()
{
    writeCommand(0x01);       // Software reset
    delay(120);

    writeCommand(0x11);       // Sleep out
    delay(120);

    writeCommand(0x3A);       // Pixel format
    writeData(0x55);          // RGB565

    writeCommand(0x36);       // Memory access control
    writeData(0x48);

    writeCommand(0x29);       // Display ON
    delay(20);
}

// --------------------------------------------------
// 5x7 font
// --------------------------------------------------

static const uint8_t font5x7[][5] PROGMEM =
{
    // A-Z
    {0x7E,0x11,0x11,0x11,0x7E},
    {0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41},
    {0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},
    {0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},
    {0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},
    {0x7F,0x04,0x08,0x10,0x7F},
    {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},
    {0x3E,0x41,0x51,0x21,0x5E},
    {0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},
    {0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},
    {0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},
    {0x61,0x51,0x49,0x45,0x43},

    // 0-9
    {0x3E,0x51,0x49,0x45,0x3E},
    {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},
    {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1E}
};

// --------------------------------------------------
// Draw character
// --------------------------------------------------

static void drawChar(
    char c,
    int x,
    int y,
    uint16_t color,
    uint8_t scale
)
{
    if (c >= 'A' && c <= 'Z')
        c -= 'A';
    else if (c >= '0' && c <= '9')
        c = 26 + (c - '0');
    else
        return;

    for (uint8_t col = 0; col < 5; col++)
    {
        uint8_t bits = pgm_read_byte(&font5x7[(uint8_t)c][col]);

        for (uint8_t row = 0; row < 7; row++)
        {
            if (bits & (1 << row))
            {
                for (uint8_t dx = 0; dx < scale; dx++)
                {
                    for (uint8_t dy = 0; dy < scale; dy++)
                    {
                        drawPixel(
                            x + col * scale + dx,
                            y + row * scale + dy,
                            color
                        );
                    }
                }
            }
        }
    }
}

// --------------------------------------------------
// Draw text
// --------------------------------------------------

static void drawText(
    const char* text,
    int x,
    int y,
    uint16_t color,
    uint8_t scale
)
{
    while (*text)
    {
        if (*text != ' ')
        {
            drawChar(
                *text,
                x,
                y,
                color,
                scale
            );
        }

        x += 6 * scale;
        text++;
    }
}
// --------------------------------------------------
// Draw integer number
// --------------------------------------------------

static void drawNumber(
    int value,
    int x,
    int y,
    uint16_t color,
    uint8_t scale
)
{
    char buffer[16];

    snprintf(
        buffer,
        sizeof(buffer),
        "%d",
        value
    );

    drawText(
        buffer,
        x,
        y,
        color,
        scale
    );
}
// --------------------------------------------------
// Draw PackCheck logo
// --------------------------------------------------

static void drawLogo()
{
    const uint16_t logoWidth = PACKCHECK_LOGO_WIDTH;
    const uint16_t logoHeight = PACKCHECK_LOGO_HEIGHT;

    const int startX =
        (TFT_WIDTH - logoWidth) / 2;

    const int startY =
        35;

    for (uint16_t y = 0; y < logoHeight; y++)
    {
        for (uint16_t x = 0; x < logoWidth; x++)
        {
            uint16_t color =
                pgm_read_word(
                    &packcheckLogo[
                        y * logoWidth + x
                    ]
                );

            drawPixel(
                startX + x,
                startY + y,
                color
            );
        }
    }
}

// --------------------------------------------------
// Public initialization
// --------------------------------------------------

void initTFT()
{
    pinMode(TFT_MOSI, OUTPUT);
    pinMode(TFT_SCLK, OUTPUT);
    pinMode(TFT_CS, OUTPUT);
    pinMode(TFT_DC, OUTPUT);
    pinMode(TFT_RST, OUTPUT);

    digitalWrite(TFT_CS, HIGH);
    digitalWrite(TFT_SCLK, LOW);
    digitalWrite(TFT_DC, HIGH);

    resetTFT();
    initILI9341();

    fillScreen(0x0000);
}

// --------------------------------------------------
// Boot page
// --------------------------------------------------

void showTFTBootPage()
{
    fillScreen(0x0000);

    drawLogo();

    drawText(
        "INITIALIZING",
        57,
        260,
        0xFFFF,
        2
    );
}

void showTFTHomePage(
    int floor,
    bool occupied,
    int battery,
    bool wifiConnected
)
{
    fillScreen(0x0000);

    drawText(
        "PACKCHECK",
        70,
        20,
        0xFFFF,
        2
    );

    drawText(
        "FLOOR",
        20,
        70,
        0xFFFF,
        2
    );

    drawText(
        "STATUS",
        20,
        125,
        0xFFFF,
        2
    );

    drawText(
        "BATTERY",
        20,
        180,
        0xFFFF,
        2
    );

    // Floor
    if (floor > 0)
    {
        drawNumber(
            floor,
            130,
            70,
            0xFFFF,
            2
        );
    }
    else
    {
        drawText(
            "?",
            130,
            70,
            0xFFFF,
            2
        );
    }

    // Occupancy
    if (occupied)
    {
        drawText(
            "OCCUPIED",
            115,
            125,
            0xFFFF,
            2
        );
    }
    else
    {
        drawText(
            "EMPTY",
            115,
            125,
            0xFFFF,
            2
        );
    }

    // Battery
    drawNumber(
        battery,
        150,
        180,
        0xFFFF,
        2
    );

    drawText(
        "%",
        185,
        180,
        0xFFFF,
        2
    );

    // Wi-Fi icon
    if (wifiConnected)
    {
        // Wi-Fi icon — bottom left
        fillRect(24, 274, 6, 6, 0xFFFF);
        fillRect(20, 282, 14, 4, 0xFFFF);
        fillRect(23, 289, 8, 4, 0xFFFF);
    }
}

// void updateTFTHomePage(bool wifiConnected)
// {
//     showTFTHomePage(wifiConnected);
// }

// --------------------------------------------------
// Calibration / Diagnostic page
// --------------------------------------------------

void showTFTCalibrationPage()
{
    fillScreen(0x0000);

    // Title
    drawText(
        "CALIBRATION",
        55,
        20,
        0xFFFF,
        2
    );

    // TOF 1 label
    drawText(
        "TOF1",
        20,
        80,
        0xFFFF,
        2
    );

    // TOF 2 label
    drawText(
        "TOF2",
        20,
        150,
        0xFFFF,
        2
    );

    // Initial readings
    updateTFTCalibrationPage();
}
// --------------------------------------------------
// Update calibration / diagnostic page
// --------------------------------------------------

void updateTFTCalibrationPage()
{
    static int lastTOF1 = -1;
    static int lastTOF2 = -1;
    static bool lastCalibrated = false;
    static bool firstUpdate = true;

    int tof1 = readTOF1();
    int tof2 = readTOF2();

    bool calibrated =
        getCalibration().calibrated;

    // ------------------------------
    // TOF 1
    // ------------------------------

    if (firstUpdate || tof1 != lastTOF1)
    {
        fillRect(
            20,
            105,
            200,
            30,
            0x0000
        );

        drawNumber(
            tof1,
            20,
            105,
            0xFFFF,
            2
        );

        drawText(
            "MM",
            100,
            105,
            0xFFFF,
            2
        );

        lastTOF1 = tof1;
    }

    // ------------------------------
    // TOF 2
    // ------------------------------

    if (firstUpdate || tof2 != lastTOF2)
    {
        fillRect(
            20,
            175,
            200,
            30,
            0x0000
        );

        drawNumber(
            tof2,
            20,
            175,
            0xFFFF,
            2
        );

        drawText(
            "MM",
            100,
            175,
            0xFFFF,
            2
        );

        lastTOF2 = tof2;
    }

    // ------------------------------
    // Calibration status
    // ------------------------------

    if (firstUpdate || calibrated != lastCalibrated)
    {
        fillRect(
            10,
            235,
            220,
            50,
            0x0000
        );

        if (calibrated)
        {
            drawText(
                "CALIBRATED",
                45,
                250,
                0x07E0,
                2
            );
        }
        else
        {
            // Green dot
            fillRect(
                20,
                253,
                12,
                12,
                0x07E0
            );

            drawText(
                "CALIBRATE",
                45,
                250,
                0xFFFF,
                2
            );
        }

        lastCalibrated = calibrated;
    }

    firstUpdate = false;
}

// --------------------------------------------------
// Position Changed Warning Page
// --------------------------------------------------

void showTFTPositionChangedPage()
{
    fillScreen(0x0000);

    // Warning title
    drawText(
        "CALIBRATION",
        55,
        45,
        0xFFFF,
        2
    );

    drawText(
        "WARNING",
        75,
        80,
        0xFFFF,
        2
    );

    // Position changed message
    drawText(
        "POSITION",
        72,
        135,
        0xFFFF,
        2
    );

    drawText(
        "CHANGED",
        78,
        170,
        0xFFFF,
        2
    );

    // Red indicator
    fillRect(
        20,
        235,
        12,
        12,
        0xF800
    );

    // Open calibration instruction
    drawText(
        "OPEN",
        50,
        230,
        0xFFFF,
        2
    );

    drawText(
        "CALIBRATION",
        50,
        255,
        0xFFFF,
        2
    );
}

void showTFTNewRequestPage()
{
    fillScreen(0x0000);

    const uint16_t GOLD = 0xFEA0;

    // NEW REQUEST
    drawText(
        "NEW REQUEST",
        54,
        115,
        GOLD,
        2
    );

    // • ACCEPT
    fillRect(
        72,
        175,
        8,
        8,
        0xFFFF
    );

    drawText(
        "ACCEPT",
        90,
        170,
        0xFFFF,
        2
    );
}

void showTFTActiveTaskPage()
{
    fillScreen(0x0000);

    const uint16_t GOLD = 0xFEA0;

    const TaskData& task = getTaskData();

    // Title
    drawText(
        "ACTIVE TASK",
        66,
        45,
        GOLD,
        2
    );

    // Floor
    drawText(
        "FLOOR",
        20,
        105,
        0xFFFF,
        2
    );

    drawNumber(
        task.requestedFloor,
        135,
        105,
        0xFFFF,
        2
    );

    // Room
    drawText(
        "ROOM",
        20,
        155,
        0xFFFF,
        2
    );

    drawText(
        task.requestedRoom.c_str(),
        135,
        155,
        0xFFFF,
        2
    );

    // Task type
    drawText(
        task.taskType.c_str(),
        20,
        215,
        0xFFFF,
        2
    );
}

void showTFTCompletedPage()
{
    fillScreen(0x0000);

    const uint16_t GREEN = 0x07E0;

    drawText(
        "TASK COMPLETED",
        36,
        150,
        GREEN,
        2
    );
}
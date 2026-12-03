/* =========================================================
 * Module  : ili9341 (driver)
 * Purpose : 2.8" 240x320 TFT (ILI9341) on hardware SPI + its
 *           power switch (MOSFET on DISPLAY_POWER, HIGH = on).
 * Origin  : v1 TFTDisplay.cpp / DisplayPowerManager.cpp.
 * Changes : - Hardware SPI with DMA at 40 MHz (v1 bit-banged the
 *             pins with digitalWrite: a full screen took ~1 s,
 *             now ~31 ms).
 *           - Back-powering fix: before the power is cut, the SPI
 *             bus is released and every TFT signal pin is driven
 *             LOW. In v1 CS/DC/RST stayed HIGH while the panel was
 *             unpowered, which fed current into the "off" display
 *             through its input pins.
 *           - power_on() leaves the panel dark; the caller draws
 *             the first frame, then calls display_on(). No garbage
 *             flash at wake-up.
 * Notes   : Blocking (power_on ~350 ms, write_area ~2 ms per
 *           16 lines). Only call from the UI task.
 * ========================================================= */
#pragma once

#include <cstdint>

namespace ili9341 {

constexpr int WIDTH  = 240;
constexpr int HEIGHT = 320;

// Largest single write_area() in bytes (sets the DMA limit).
constexpr int MAX_WRITE_BYTES = WIDTH * 16 * 2;

bool init();          // pins to a safe state, display power OFF
bool power_on();      // power + reset + init sequence, panel still dark
void display_on();    // show what has been written
void power_off();     // release pins LOW, then cut power
bool is_powered();

// Write a rectangle. px = w*h pixels, big-endian RGB565, in
// DMA-capable memory, w*h*2 <= MAX_WRITE_BYTES.
bool write_area(int x, int y, int w, int h, const uint16_t* px);

} // namespace ili9341

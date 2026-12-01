/* =========================================================
 * Module  : gfx (ui)
 * Purpose : Drawing into a full-screen frame buffer (in PSRAM)
 *           and sending only what changed to the display.
 * Method  : - Pages are always drawn completely into the frame
 *             buffer (simple, no "what do I need to erase" bugs).
 *           - flush() compares with what the panel already shows
 *             and sends only changed 16-line bands. A changing
 *             number costs ~1 ms, a new page ~31 ms. No flicker.
 *           - Text and round shapes are anti-aliased.
 * Colors  : RGB565 (use rgb() to build them).
 * Notes   : UI task only (not thread-safe).
 * ========================================================= */
#pragma once

#include <cstdint>
#include "ui/fonts.h"

namespace gfx {

constexpr int W = 240;
constexpr int H = 320;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return uint16_t(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

bool init();                 // allocate buffers
void invalidate();           // panel content unknown: next flush sends all
bool flush();                // send changed areas; false on SPI error
int  last_flush_bytes();     // bytes sent by the last flush (diagnostics)

// ---------------------------------------------------------
// SECTION: Shapes
// ---------------------------------------------------------
void clear(uint16_t c);
void fill_rect(int x, int y, int w, int h, uint16_t c);
void fill_round_rect(int x, int y, int w, int h, int r, uint16_t c);
void fill_circle(int cx, int cy, int r, uint16_t c);
void ring(int cx, int cy, int r, int thickness, uint16_t c);
// Wi-Fi style arc: ring part pointing up, +/-45 degrees.
void arc_up(int cx, int cy, int r, int thickness, uint16_t c);
void line(int x0, int y0, int x1, int y1, int width, uint16_t c);
void fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c);
void image(int x, int y, int w, int h, const uint16_t* px);

// ---------------------------------------------------------
// SECTION: Text (y = top of the text line)
// ---------------------------------------------------------
int  text_width(const Font& f, const char* s);
void text(int x, int y, const Font& f, uint16_t c, const char* s);
void text_center(int cx, int y, const Font& f, uint16_t c, const char* s);
void text_right(int right, int y, const Font& f, uint16_t c, const char* s);

} // namespace gfx

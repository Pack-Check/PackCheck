/* =========================================================
 * Module  : logo (ui)
 * Purpose : PackCheck boot logo, RGB565, stored in flash (80 KB).
 * ========================================================= */
#pragma once

#include <cstdint>

constexpr int LOGO_W = 200;
constexpr int LOGO_H = 200;
extern const uint16_t LOGO_RGB565[LOGO_W * LOGO_H];

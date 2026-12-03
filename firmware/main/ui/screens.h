/* =========================================================
 * Module  : screens (ui)
 * Purpose : Draws one complete page from the model into the
 *           frame buffer. Layout and colours live here only.
 * Style   : Black + gold, matching the PackCheck logo.
 *           Portrait 240 x 320.
 * ========================================================= */
#pragma once

#include "ui/ui_model.h"

namespace screens {

void draw(const ui::Model& m);

} // namespace screens

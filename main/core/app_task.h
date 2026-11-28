/* =========================================================
 * Module  : app_task
 * Purpose : The cart's main loop. Runs every 10 ms, updates all
 *           drivers/services and reacts to their events.
 * Notes   : Must never block. Anything slow (network, TLS)
 *           belongs in the connectivity task, not here.
 *           Step 2: contains a button/buzzer test mapping that
 *           is replaced by the real TaskManager in Step 4.
 * ========================================================= */
#pragma once

namespace app_task {

bool start();

} // namespace app_task

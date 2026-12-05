/* =========================================================
 * Module  : clock
 * Purpose : One time source for all modules (milliseconds).
 * Notes   : 32-bit ms wraps after ~49 days. Always compare
 *           times as (now - start) >= duration; unsigned
 *           subtraction stays correct across the wrap.
 * ========================================================= */
#pragma once

#include <cstdint>
#include "esp_timer.h"

namespace clock_ms {

inline uint32_t now()
{
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

inline bool elapsed(uint32_t since, uint32_t duration_ms)
{
    return (now() - since) >= duration_ms;
}

} // namespace clock_ms

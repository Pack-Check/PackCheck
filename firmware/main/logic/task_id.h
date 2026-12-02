/* =========================================================
 * Module  : task_id (logic)
 * Purpose : One size for the server's taskId everywhere on the cart.
 * Rule    : at most TASK_ID_MAX_LEN characters (a UUID is 36).
 *           A longer taskId is REJECTED, never shortened: a shortened
 *           ID would come back in status as a different ID, and the
 *           backend could not match it to its task (PR #39 review).
 *           Documented in documentation/mqtt-contract.md.
 * ========================================================= */
#pragma once

#include <cstddef>
#include <cstring>

namespace logic {

constexpr std::size_t TASK_ID_MAX_LEN = 39;
constexpr std::size_t TASK_ID_SIZE    = TASK_ID_MAX_LEN + 1;   // buffer size (with '\0')

// nullptr (no taskId sent) is allowed: the cart then works without one.
inline bool task_id_fits(const char* id)
{
    return !id || std::strlen(id) <= TASK_ID_MAX_LEN;
}

} // namespace logic

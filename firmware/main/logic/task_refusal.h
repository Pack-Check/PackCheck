#pragma once
// Pure decision rules for correlated task refusal telemetry:
//   - stamps rejected taskId onto outgoing one-shot refusal status
//   - preserves the prior active/idle taskId in mqtt_link reconnect state
#include <cstddef>
#include <cstdio>

namespace logic {

inline void set_refused_task_id(char* dst, std::size_t dst_size, const char* rejected_task_id)
{
    if (!dst || dst_size == 0) return;
    std::snprintf(dst, dst_size, "%s", rejected_task_id ? rejected_task_id : "");
}

inline void sanitize_latest_after_publish(
        char* latest_task_id,
        std::size_t latest_task_id_size,
        char* latest_refused,
        bool has_prev,
        const char* prev_task_id)
{
    if (latest_refused && latest_refused[0] != '\0') {
        set_refused_task_id(
                latest_task_id,
                latest_task_id_size,
                has_prev ? prev_task_id : "");
        latest_refused[0] = '\0';
    }
}

} // namespace logic

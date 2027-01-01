#pragma once
// Pure decision rule for gating incoming task assignments before task::assign().
// Ensures maintenance mode and active firmware updates always block new tasks.

namespace logic {

enum class TaskAssignGate {
    Allow,
    RefuseUpdating,
    RefuseMaintenance,
};

inline TaskAssignGate evaluate_task_assign_gate(bool ota_busy, bool maintenance)
{
    if (ota_busy)    return TaskAssignGate::RefuseUpdating;
    if (maintenance) return TaskAssignGate::RefuseMaintenance;
    return TaskAssignGate::Allow;
}

} // namespace logic

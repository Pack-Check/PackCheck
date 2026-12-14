// logic/task_assignment_rule.h: used by core/app_task
#include "check.h"
#include "logic/task_assignment_rule.h"

TEST(task_assignment_allows_normal_active_cart)
{
    CHECK(logic::evaluate_task_assign_gate(false, false) == logic::TaskAssignGate::Allow);
}

TEST(task_assignment_refuses_maintenance_cart)
{
    CHECK(logic::evaluate_task_assign_gate(false, true) == logic::TaskAssignGate::RefuseMaintenance);
}

TEST(task_assignment_refuses_updating_cart_before_maintenance)
{
    CHECK(logic::evaluate_task_assign_gate(true, false) == logic::TaskAssignGate::RefuseUpdating);
    CHECK(logic::evaluate_task_assign_gate(true, true) == logic::TaskAssignGate::RefuseUpdating);
}

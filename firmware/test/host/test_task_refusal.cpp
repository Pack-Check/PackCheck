// logic/task_refusal.h: used by core/app_task and net/mqtt_link
#include "check.h"
#include "logic/task_id.h"
#include "logic/task_refusal.h"

#include <string>

TEST(task_refusal_stamps_rejected_id_when_cart_is_idle)
{
    char status_task_id[logic::TASK_ID_SIZE] = "";
    logic::set_refused_task_id(status_task_id, sizeof status_task_id, "req-idle-refused");
    CHECK(std::string(status_task_id) == "req-idle-refused");
}

TEST(task_refusal_overrides_active_task_id_on_busy_refusal)
{
    char status_task_id[logic::TASK_ID_SIZE] = "req-active-1";
    logic::set_refused_task_id(status_task_id, sizeof status_task_id, "req-busy-2");
    CHECK(std::string(status_task_id) == "req-busy-2");
}

TEST(task_refusal_clears_active_id_when_rejected_request_has_no_id)
{
    char status_task_id[logic::TASK_ID_SIZE] = "req-active-1";
    logic::set_refused_task_id(status_task_id, sizeof status_task_id, "");
    CHECK(std::string(status_task_id) == "");

    char status_task_id_null[logic::TASK_ID_SIZE] = "req-active-1";
    logic::set_refused_task_id(status_task_id_null, sizeof status_task_id_null, nullptr);
    CHECK(std::string(status_task_id_null) == "");
}

TEST(task_refusal_preserves_prior_active_task_id_in_reconnect_state)
{
    char latest_task_id[logic::TASK_ID_SIZE] = "req-busy-2";
    char latest_refused[16] = "BUSY";

    logic::sanitize_latest_after_publish(
            latest_task_id,
            sizeof latest_task_id,
            latest_refused,
            true,
            "req-active-1");

    CHECK(std::string(latest_task_id) == "req-active-1");
    CHECK(std::string(latest_refused) == "");
}

TEST(task_refusal_clears_rejected_id_when_no_prior_task_existed)
{
    char latest_task_id[logic::TASK_ID_SIZE] = "req-maint-1";
    char latest_refused[16] = "MAINTENANCE";

    logic::sanitize_latest_after_publish(
            latest_task_id,
            sizeof latest_task_id,
            latest_refused,
            true,
            "");

    CHECK(std::string(latest_task_id) == "");
    CHECK(std::string(latest_refused) == "");
}

TEST(task_refusal_leaves_normal_status_untouched)
{
    char latest_task_id[logic::TASK_ID_SIZE] = "req-accepted-1";
    char latest_refused[16] = "";

    logic::sanitize_latest_after_publish(
            latest_task_id,
            sizeof latest_task_id,
            latest_refused,
            true,
            "req-prev");

    CHECK(std::string(latest_task_id) == "req-accepted-1");
    CHECK(std::string(latest_refused) == "");
}

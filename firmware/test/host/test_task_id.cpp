// logic/task_id.h: used by mqtt_link, net_bus, app/task
#include "check.h"
#include "logic/task_id.h"

#include <string>

TEST(task_id_uuid_fits)
{
    CHECK(logic::task_id_fits("3f2b8c1e-6d4a-4b7e-9a1c-2e5f7d9b0a12"));   // 36
}

TEST(task_id_limit_edges)
{
    std::string max(logic::TASK_ID_MAX_LEN, 'a');
    std::string over(logic::TASK_ID_MAX_LEN + 1, 'a');
    CHECK(logic::task_id_fits(max.c_str()));
    CHECK(!logic::task_id_fits(over.c_str()));       // rejected, never shortened
}

TEST(task_id_old_24_byte_limit_is_gone)
{
    CHECK(logic::task_id_fits("ABCDEFGHIJKLMNOPQRSTUVWXYZ"));   // 26: used to be cut to 23
}

TEST(task_id_missing_is_allowed)
{
    CHECK(logic::task_id_fits(nullptr));
    CHECK(logic::task_id_fits(""));
}

TEST(task_id_buffer_has_room_for_terminator)
{
    CHECK_EQ(logic::TASK_ID_SIZE, logic::TASK_ID_MAX_LEN + 1);
}

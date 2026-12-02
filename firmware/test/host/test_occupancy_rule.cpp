// logic/occupancy_rule.h: used by services/occupancy
#include "check.h"
#include "logic/occupancy_rule.h"

using logic::SensorView;

namespace {
constexpr int FAR_THR = 100;   // services/occupancy.cpp FAR_THRESHOLD_MM
}

TEST(occupancy_bag_closer_than_threshold_is_load)
{
    int diff = 0;
    CHECK(logic::sensor_sees_load({ true, false, 600 }, 750, FAR_THR, diff));
    CHECK_EQ(diff, 150);
}

TEST(occupancy_small_change_is_not_load)
{
    int diff = 0;
    CHECK(!logic::sensor_sees_load({ true, false, 700 }, 750, FAR_THR, diff));
    CHECK_EQ(diff, 50);
}

TEST(occupancy_exact_threshold_is_load)
{
    int diff = 0;
    CHECK(logic::sensor_sees_load({ true, false, 650 }, 750, FAR_THR, diff));
}

TEST(occupancy_no_target_baseline_anything_in_range_is_load)
{
    int diff = 0;
    CHECK(logic::sensor_sees_load({ true, false, 1200 }, logic::BASELINE_NO_TARGET, FAR_THR, diff));
    CHECK_EQ(diff, logic::DIFF_NO_BASELINE);
}

TEST(occupancy_sensor_seeing_nothing_is_not_load)
{
    int diff = 0;
    CHECK(!logic::sensor_sees_load({ true, true, 300 }, 750, FAR_THR, diff));
    CHECK(!logic::sensor_sees_load({ true, true, 300 }, logic::BASELINE_NO_TARGET, FAR_THR, diff));
}

TEST(occupancy_unusable_sensor_is_not_load)
{
    int diff = 7;
    CHECK(!logic::sensor_sees_load({ false, false, 100 }, 750, FAR_THR, diff));
    CHECK_EQ(diff, 0);
    CHECK(!logic::sensor_sees_load({ true, false, 0 }, 750, FAR_THR, diff));
}

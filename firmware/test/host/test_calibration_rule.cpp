// logic/calibration_rule.h: used by services/calibration
#include "check.h"
#include "logic/calibration_rule.h"

using logic::Baseline;

namespace {
const logic::BaselineParams P{ 75, 60, 10 };   // firmware: SAMPLES, MIN_VALID_PCT, MAX_NOTARGET_PCT
}

TEST(calib_enough_samples_gives_median)
{
    int buf[75];
    for (int i = 0; i < 60; i++) buf[i] = 400 + (i % 7);   // 80% valid
    buf[0] = 5;                                            // spike: median ignores it
    int mm = 0;
    CHECK(logic::decide_baseline(buf, 60, false, P, mm) == Baseline::Value);
    CHECK(mm >= 400 && mm <= 406);
}

TEST(calib_sensor_down_at_end_with_enough_samples_uses_median)
{
    // PR #39 review case: sensor fails near the end after enough good samples
    int buf[75];
    for (int i = 0; i < 70; i++) buf[i] = 500;
    int mm = 0;
    CHECK(logic::decide_baseline(buf, 70, true, P, mm) == Baseline::Value);
    CHECK_EQ(mm, 500);
}

TEST(calib_sensor_down_is_never_no_target)
{
    // Used to be stored as NO_TARGET -> empty cart looked occupied later
    int buf[75];
    int mm = 0;
    CHECK(logic::decide_baseline(buf, 0, true, P, mm) == Baseline::SensorDown);
    for (int i = 0; i < 20; i++) buf[i] = 500;
    CHECK(logic::decide_baseline(buf, 20, true, P, mm) == Baseline::SensorDown);
}

TEST(calib_working_sensor_seeing_nothing_is_no_target)
{
    int buf[75];
    int mm = 0;
    CHECK(logic::decide_baseline(buf, 0, false, P, mm) == Baseline::NoTarget);
    for (int i = 0; i < 7; i++) buf[i] = 1500;              // 9% <= 10%
    CHECK(logic::decide_baseline(buf, 7, false, P, mm) == Baseline::NoTarget);
}

TEST(calib_in_between_is_unstable)
{
    int buf[75];
    for (int i = 0; i < 30; i++) buf[i] = 500;              // 40%
    int mm = 0;
    CHECK(logic::decide_baseline(buf, 30, false, P, mm) == Baseline::Unstable);
}

TEST(calib_threshold_edges)
{
    int buf[75];
    for (int i = 0; i < 75; i++) buf[i] = 300;
    int mm = 0;
    CHECK(logic::decide_baseline(buf, 45, false, P, mm) == Baseline::Value);    // 60% exactly
    CHECK(logic::decide_baseline(buf, 44, false, P, mm) == Baseline::Unstable); // 58%
    CHECK(logic::decide_baseline(buf, 8, false, P, mm) == Baseline::NoTarget);  // 10% (integer %)
    CHECK(logic::decide_baseline(buf, 9, false, P, mm) == Baseline::Unstable);  // 12%
}

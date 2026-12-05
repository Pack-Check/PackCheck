// logic/floor_rule.h: used by floor_detect, beacons, ble_scan
#include "check.h"
#include "logic/floor_rule.h"

using logic::FloorAction;
using logic::FloorSignal;

namespace {
const logic::FloorParams P{ -65, 3, 6 };   // firmware defaults: threshold, MIN_HITS, MARGIN_DB
struct Seen { int floor; int rssi; int hits; };
}

// ---------- floor range ----------
TEST(floor_range_0_to_127)
{
    CHECK(logic::floor_valid(0));
    CHECK(logic::floor_valid(127));
    CHECK(!logic::floor_valid(128));    // used to be accepted and wrap to negative
    CHECK(!logic::floor_valid(199));
    CHECK(!logic::floor_valid(-1));
}

// ---------- best per floor ----------
TEST(best_per_floor_takes_first_strongest_of_each)
{
    Seen in[] = { { 3, -50, 5 }, { 2, -55, 4 }, { 3, -70, 9 }, { 2, -80, 1 } };
    FloorSignal out[4];
    int m = logic::best_per_floor(in, 4, out, 4);
    CHECK_EQ(m, 2);
    CHECK_EQ(out[0].floor, 3); CHECK_EQ(out[0].rssi, -50); CHECK_EQ(out[0].hits, 5);
    CHECK_EQ(out[1].floor, 2); CHECK_EQ(out[1].rssi, -55);
}

TEST(best_per_floor_respects_max)
{
    Seen in[] = { { 1, -50, 5 }, { 2, -55, 5 }, { 3, -60, 5 } };
    FloorSignal out[2];
    CHECK_EQ(logic::best_per_floor(in, 3, out, 2), 2);
}

// ---------- decision rules ----------
TEST(floor_unknown_first_close_beacon_wins_without_motion)
{
    FloorSignal f[] = { { 4, -60, 5 } };
    auto d = logic::decide_floor(f, 1, -1, false, P);
    CHECK(d.action == FloorAction::First);
    CHECK_EQ(d.best.floor, 4);
}

TEST(floor_rule1_not_close_enough_keeps)
{
    FloorSignal f[] = { { 4, -70, 9 } };          // below -65
    CHECK(logic::decide_floor(f, 1, 2, true, P).action == FloorAction::Keep);
}

TEST(floor_rule2_too_few_packets_keeps)
{
    FloorSignal f[] = { { 4, -50, 2 } };          // < 3 hits
    CHECK(logic::decide_floor(f, 1, 2, true, P).action == FloorAction::Keep);
}

TEST(floor_rule3_needs_6db_over_current_floor)
{
    FloorSignal f[] = { { 2, -60, 5 }, { 4, -55, 5 } };   // only 5 dB stronger
    auto d = logic::decide_floor(f, 2, 2, true, P);
    CHECK(d.action == FloorAction::BlockMargin);
    CHECK_EQ(d.mine_rssi, -60);
}

TEST(floor_rule3_exactly_6db_switches)
{
    FloorSignal f[] = { { 2, -60, 5 }, { 4, -54, 5 } };
    CHECK(logic::decide_floor(f, 2, 2, true, P).action == FloorAction::Switch);
}

TEST(floor_rule4_parked_cart_never_switches)
{
    FloorSignal f[] = { { 4, -40, 9 } };
    CHECK(logic::decide_floor(f, 1, 2, false, P).action == FloorAction::BlockParked);
}

TEST(floor_switches_when_moved_and_current_not_heard)
{
    FloorSignal f[] = { { 4, -60, 5 } };
    auto d = logic::decide_floor(f, 1, 2, true, P);
    CHECK(d.action == FloorAction::Switch);
    CHECK_EQ(d.best.floor, 4);
}

TEST(floor_strongest_close_floor_is_current_keeps)
{
    FloorSignal f[] = { { 2, -45, 5 }, { 3, -60, 5 } };
    CHECK(logic::decide_floor(f, 2, 2, true, P).action == FloorAction::Keep);
}

TEST(floor_nothing_heard_keeps)
{
    CHECK(logic::decide_floor(nullptr, 0, 2, true, P).action == FloorAction::Keep);
}

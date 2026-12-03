// logic/top_n.h: used by ble_scan::snapshot()
#include "check.h"
#include "logic/top_n.h"

namespace {
struct Item { int id; int rssi; };
}

TEST(top_n_keeps_strongest_even_when_they_come_last)
{
    // PR #39 review case: 48 tracked, 24 asked, strongest at the end
    Item out[24];
    logic::TopN<Item> top(out, 24);
    for (int i = 0; i < 47; i++) top.offer({ i, -90 + (i % 5) });   // weak: -90..-86
    top.offer({ 99, -40 });                                          // strong, last
    int n = top.finish();
    CHECK_EQ(n, 24);
    CHECK_EQ(out[0].id, 99);
    CHECK_EQ(out[0].rssi, -40);
}

TEST(top_n_sorted_strongest_first)
{
    Item out[3];
    logic::TopN<Item> top(out, 3);
    top.offer({ 1, -70 });
    top.offer({ 2, -50 });
    top.offer({ 3, -90 });
    top.offer({ 4, -60 });     // replaces -90
    top.offer({ 5, -95 });     // weaker than all kept: dropped
    int n = top.finish();
    CHECK_EQ(n, 3);
    CHECK_EQ(out[0].rssi, -50);
    CHECK_EQ(out[1].rssi, -60);
    CHECK_EQ(out[2].rssi, -70);
}

TEST(top_n_fewer_than_max)
{
    Item out[8];
    logic::TopN<Item> top(out, 8);
    top.offer({ 1, -80 });
    top.offer({ 2, -60 });
    CHECK_EQ(top.finish(), 2);
    CHECK_EQ(out[0].id, 2);
}

TEST(top_n_equal_strength_does_not_replace)
{
    Item out[1];
    logic::TopN<Item> top(out, 1);
    CHECK(top.offer({ 1, -60 }));
    CHECK(!top.offer({ 2, -60 }));
    top.finish();
    CHECK_EQ(out[0].id, 1);
}

TEST(top_n_zero_max)
{
    Item out[1] = { { 7, -1 } };
    logic::TopN<Item> top(out, 0);
    CHECK(!top.offer({ 1, -10 }));
    CHECK_EQ(top.finish(), 0);
    CHECK_EQ(out[0].id, 7);          // untouched
}

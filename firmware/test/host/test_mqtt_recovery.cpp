// logic/mqtt_recovery.h: used by net/mqtt_link
#include "check.h"
#include "logic/mqtt_recovery.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct FakeStatus {
    char task_status[24];
    char task_id[40];
    char refused[16];
};

FakeStatus make_status(const char* status, const char* id, const char* refused = "")
{
    FakeStatus s = {};
    std::snprintf(s.task_status, sizeof s.task_status, "%s", status);
    std::snprintf(s.task_id, sizeof s.task_id, "%s", id);
    std::snprintf(s.refused, sizeof s.refused, "%s", refused);
    return s;
}

constexpr uint32_t HELLO_WAIT_MS = 1500;
constexpr uint32_t RETRY_MS = 1000;

} // namespace

TEST(mqtt_recovery_waits_for_hello_before_flush_and_hello)
{
    logic::MqttRecoveryState r;
    logic::OfflineQueue<FakeStatus, 16> q;
    q.push(make_status("WAITING_FOR_ACCEPT", "T-1"), 1000);

    r.on_connected(2000);
    CHECK(!r.can_publish_live(true, q.size()));
    CHECK(!r.flush_due(true, q.size(), 3499, HELLO_WAIT_MS, RETRY_MS));
    CHECK(!r.hello_due(true, q.size(), 3499, HELLO_WAIT_MS, RETRY_MS));

    CHECK(r.flush_due(true, q.size(), 3500, HELLO_WAIT_MS, RETRY_MS));
    CHECK(!r.hello_due(true, q.size(), 3500, HELLO_WAIT_MS, RETRY_MS));

    q.pop();
    r.on_flush_succeeded();
    CHECK(r.hello_due(true, q.size(), 3500, HELLO_WAIT_MS, RETRY_MS));
    r.on_hello_sent();
    CHECK(r.can_publish_live(true, q.size()));
}

TEST(mqtt_recovery_preserves_fifo_order_and_backs_off_on_enqueue_failure)
{
    logic::MqttRecoveryState r;
    logic::OfflineQueue<FakeStatus, 16> q;
    q.push(make_status("WAITING_FOR_ACCEPT", "T-1"), 100);
    q.push(make_status("WAITING", "T-1"), 200);
    q.push(make_status("IN_PROGRESS", "T-1"), 300);

    r.on_connected(1000);
    CHECK(r.flush_due(true, q.size(), 2500, HELLO_WAIT_MS, RETRY_MS));

    // First item succeeds, second fails (simulated outbox full)
    std::vector<std::string> sent;
    sent.push_back(q.front().item.task_status);
    q.pop();
    r.on_enqueue_failed(2500);

    // Must hold remaining items and wait RETRY_MS before retrying
    CHECK_EQ(q.size(), 2);
    CHECK(!r.can_publish_live(true, q.size()));
    CHECK(!r.flush_due(true, q.size(), 3499, HELLO_WAIT_MS, RETRY_MS));
    CHECK(r.flush_due(true, q.size(), 3500, HELLO_WAIT_MS, RETRY_MS));

    // Retry succeeds: remaining items delivered in FIFO order, then hello
    while (!q.empty()) {
        sent.push_back(q.front().item.task_status);
        q.pop();
    }
    r.on_flush_succeeded();
    CHECK_EQ(sent.size(), 3);
    CHECK(sent[0] == "WAITING_FOR_ACCEPT");
    CHECK(sent[1] == "WAITING");
    CHECK(sent[2] == "IN_PROGRESS");
    CHECK(r.hello_due(true, q.size(), 3500, HELLO_WAIT_MS, RETRY_MS));
}

TEST(mqtt_recovery_retries_hello_after_enqueue_failure)
{
    logic::MqttRecoveryState r;
    r.on_connected(5000);

    CHECK(r.hello_due(true, 0, 6500, HELLO_WAIT_MS, RETRY_MS));
    r.on_enqueue_failed(6500);

    CHECK(r.hello_pending);
    CHECK(!r.can_publish_live(true, 0));
    CHECK(!r.hello_due(true, 0, 7499, HELLO_WAIT_MS, RETRY_MS));
    CHECK(r.hello_due(true, 0, 7500, HELLO_WAIT_MS, RETRY_MS));

    r.on_hello_sent();
    CHECK(!r.hello_pending);
    CHECK(r.can_publish_live(true, 0));
}

TEST(mqtt_recovery_keeps_hello_pending_until_status_is_available)
{
    logic::MqttRecoveryState r;
    logic::OfflineQueue<FakeStatus, 16> q;
    bool have_latest = false;
    r.on_connected(5000);

    CHECK(q.empty());
    CHECK(r.hello_due(true, q.size(), 6500, HELLO_WAIT_MS, RETRY_MS));

    // No latest application status exists yet, so preserve the pending hello.
    if (r.hello_due(true, q.size(), 6500, HELLO_WAIT_MS, RETRY_MS)) {
        if (have_latest) r.on_hello_sent();
        else r.on_enqueue_failed(6500);
    }
    CHECK(r.hello_pending);
    CHECK(!r.hello_due(true, q.size(), 7499, HELLO_WAIT_MS, RETRY_MS));

    // Once a status exists, the pending hello can be delivered after retry backoff.
    const FakeStatus latest = make_status("IDLE", "");
    have_latest = latest.task_status[0] != '\0';
    CHECK(r.hello_due(true, q.size(), 7500, HELLO_WAIT_MS, RETRY_MS));
    if (have_latest) r.on_hello_sent();

    CHECK(!r.hello_pending);
    CHECK(r.can_publish_live(true, q.size()));
}

TEST(mqtt_recovery_disconnect_during_hello_wait_resets_state_and_keeps_queue)
{
    logic::MqttRecoveryState r;
    logic::OfflineQueue<FakeStatus, 16> q;
    q.push(make_status("COMPLETED", "T-9"), 1000);

    r.on_connected(2000);
    r.on_enqueue_failed(3500);
    CHECK(r.retry_wait);

    r.on_disconnected();
    CHECK(!r.hello_pending);
    CHECK(!r.retry_wait);
    CHECK_EQ(q.size(), 1);
    CHECK(!r.flush_due(false, q.size(), 4000, HELLO_WAIT_MS, RETRY_MS));

    r.on_connected(8000);
    CHECK(!r.flush_due(true, q.size(), 9499, HELLO_WAIT_MS, RETRY_MS));
    CHECK(r.flush_due(true, q.size(), 9500, HELLO_WAIT_MS, RETRY_MS));
}

TEST(mqtt_recovery_queue_drops_oldest_when_full)
{
    logic::OfflineQueue<int, 4> q;
    CHECK(!q.push(1, 10));
    CHECK(!q.push(2, 20));
    CHECK(!q.push(3, 30));
    CHECK(!q.push(4, 40));
    CHECK(q.full());

    CHECK(q.push(5, 50));
    CHECK_EQ(q.size(), 4);
    CHECK_EQ(q.front().item, 2);
    q.pop();
    CHECK_EQ(q.front().item, 3);
    q.pop();
    CHECK_EQ(q.front().item, 4);
    q.pop();
    CHECK_EQ(q.front().item, 5);
    q.pop();
    CHECK(q.empty());
}

TEST(mqtt_recovery_is_task_event_filters_non_task_changes)
{
    CHECK(!logic::is_task_event(false, "", "", "IDLE", "", ""));
    CHECK(logic::is_task_event(false, "", "", "IDLE", "T-1", "NOT_READY"));
    CHECK(!logic::is_task_event(true, "IDLE", "", "IDLE", "", ""));
    CHECK(logic::is_task_event(true, "IDLE", "", "WAITING_FOR_ACCEPT", "T-1", ""));
    CHECK(logic::is_task_event(true, "WAITING", "T-1", "WAITING", "T-2", ""));
    CHECK(logic::is_task_event(true, "WAITING", "T-1", "WAITING", "T-2", "BUSY"));
}

TEST(mqtt_recovery_handles_32bit_ms_wrap_around)
{
    uint32_t near_wrap = UINT32_MAX - 500u;
    uint32_t after_wrap = near_wrap + 1500u; // wraps past 0
    CHECK(logic::elapsed_ms(after_wrap, near_wrap, 1500u));
    CHECK(!logic::elapsed_ms(near_wrap + 1499u, near_wrap, 1500u));
    CHECK_EQ(logic::ago_seconds(near_wrap + 12300u, near_wrap), 12);

    logic::MqttRecoveryState r;
    r.on_connected(near_wrap);
    CHECK(!r.hello_due(true, 0, near_wrap + 1499u, HELLO_WAIT_MS, RETRY_MS));
    CHECK(r.hello_due(true, 0, after_wrap, HELLO_WAIT_MS, RETRY_MS));
}

TEST(mqtt_recovery_blocks_live_publish_while_queue_non_empty)
{
    logic::MqttRecoveryState r;
    logic::OfflineQueue<FakeStatus, 16> q;

    // Live publish fails silently before disconnect event arrives
    CHECK(r.can_publish_live(true, q.size()));
    q.push(make_status("IN_PROGRESS", "T-42"), 10000);
    r.on_enqueue_failed(10000);

    // Subsequent live task event must queue behind it (not jump ahead)
    CHECK(!r.can_publish_live(true, q.size()));
    q.push(make_status("CART_REACHED_GUEST", "T-42"), 10200);
    CHECK_EQ(q.size(), 2);

    CHECK(!r.flush_due(true, q.size(), 10999, HELLO_WAIT_MS, RETRY_MS));
    CHECK(r.flush_due(true, q.size(), 11000, HELLO_WAIT_MS, RETRY_MS));
    CHECK(std::strcmp(q.front().item.task_status, "IN_PROGRESS") == 0);
    q.pop();
    CHECK(std::strcmp(q.front().item.task_status, "CART_REACHED_GUEST") == 0);
    q.pop();
    r.on_flush_succeeded();
    CHECK(r.can_publish_live(true, q.size()));
}

TEST(mqtt_recovery_multi_cycle_reconnect_soak)
{
    logic::MqttRecoveryState r;
    logic::OfflineQueue<FakeStatus, 16> q;
    uint32_t t = 0;
    int dropped = 0;
    int sent_count = 0;
    int hello_count = 0;

    for (int cycle = 0; cycle < 500; ++cycle) {
        r.on_disconnected();
        t += 5000;
        if (q.push(make_status("WAITING_FOR_ACCEPT", "T-SOAK"), t)) dropped++;
        t += 2000;
        if (q.push(make_status("COMPLETED", "T-SOAK"), t)) dropped++;
        t += 3000;

        r.on_connected(t);
        t += HELLO_WAIT_MS;
        CHECK(r.flush_due(true, q.size(), t, HELLO_WAIT_MS, RETRY_MS));

        // Inject transient enqueue failure every 5th cycle
        if (cycle % 5 == 0) {
            r.on_enqueue_failed(t);
            t += RETRY_MS;
            CHECK(r.flush_due(true, q.size(), t, HELLO_WAIT_MS, RETRY_MS));
        }

        while (!q.empty()) {
            sent_count++;
            q.pop();
        }
        r.on_flush_succeeded();
        CHECK(r.hello_due(true, q.size(), t, HELLO_WAIT_MS, RETRY_MS));
        r.on_hello_sent();
        hello_count++;
        CHECK(r.can_publish_live(true, q.size()));
    }

    CHECK_EQ(dropped, 0);
    CHECK_EQ(sent_count, 1000);
    CHECK_EQ(hello_count, 500);
    CHECK(q.empty());
}

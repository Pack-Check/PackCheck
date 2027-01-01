/* =========================================================
 * Module  : mqtt_recovery (logic)
 * Purpose : Pure reconnect, offline-queue, and retry-backoff
 *           rules for mqtt_link.
 *           - Keeps task events in FIFO order across disconnects
 *             and transient enqueue failures (outbox full /
 *             silent broker loss).
 *           - Defers the post-connect hello (fw, rssi, up) until
 *             retained mode has had time to arrive AND all queued
 *             offline task events have been enqueued.
 *           - Retries failed enqueues with a bounded backoff
 *             instead of dropping events or spamming the client.
 * Notes   : Header-only C++17 with no ESP-IDF dependencies so
 *           host unit tests can verify recovery behavior directly.
 * ========================================================= */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace logic {

inline bool elapsed_ms(uint32_t now_ms, uint32_t since_ms, uint32_t duration_ms)
{
    return (now_ms - since_ms) >= duration_ms;
}

inline int ago_seconds(uint32_t now_ms, uint32_t event_ms)
{
    return static_cast<int>((now_ms - event_ms) / 1000u);
}

inline bool is_task_event(bool has_prev,
                          const char* last_task_status,
                          const char* last_task_id,
                          const char* next_task_status,
                          const char* next_task_id,
                          const char* next_refused)
{
    if (next_refused && next_refused[0] != '\0') return true;
    if (!has_prev) return false;
    const char* ls = last_task_status ? last_task_status : "";
    const char* li = last_task_id ? last_task_id : "";
    const char* ns = next_task_status ? next_task_status : "";
    const char* ni = next_task_id ? next_task_id : "";
    return std::strcmp(ns, ls) != 0 || std::strcmp(ni, li) != 0;
}

template <typename T, std::size_t Capacity>
class OfflineQueue {
public:
    struct Entry {
        T item;
        uint32_t at_ms;
    };

    static_assert(Capacity > 0, "OfflineQueue capacity must be positive");

    // Returns true if the queue was full and the oldest entry was dropped.
    bool push(const T& item, uint32_t now_ms)
    {
        bool dropped = false;
        if (count_ == Capacity) {
            head_ = (head_ + 1) % Capacity;
            count_--;
            dropped = true;
        }
        buf_[(head_ + count_) % Capacity] = { item, now_ms };
        count_++;
        return dropped;
    }

    const Entry& front() const { return buf_[head_]; }

    void pop()
    {
        if (count_ == 0) return;
        head_ = (head_ + 1) % Capacity;
        count_--;
    }

    void clear()
    {
        head_ = 0;
        count_ = 0;
    }

    std::size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    bool full() const { return count_ == Capacity; }

private:
    Entry buf_[Capacity] = {};
    std::size_t head_ = 0;
    std::size_t count_ = 0;
};

struct MqttRecoveryState {
    bool hello_pending = false;
    bool retry_wait = false;
    uint32_t connected_at_ms = 0;
    uint32_t retry_since_ms = 0;

    void on_connected(uint32_t now_ms)
    {
        hello_pending = true;
        retry_wait = false;
        connected_at_ms = now_ms;
    }

    void on_disconnected()
    {
        hello_pending = false;
        retry_wait = false;
    }

    bool can_publish_live(bool connected, std::size_t queue_count) const
    {
        return connected && !hello_pending && queue_count == 0;
    }

    bool flush_due(bool connected, std::size_t queue_count,
                   uint32_t now_ms, uint32_t hello_wait_ms,
                   uint32_t retry_ms) const
    {
        if (!connected || queue_count == 0) return false;
        if (retry_wait) return elapsed_ms(now_ms, retry_since_ms, retry_ms);
        if (hello_pending) return elapsed_ms(now_ms, connected_at_ms, hello_wait_ms);
        return true;
    }

    bool hello_due(bool connected, std::size_t queue_count,
                   uint32_t now_ms, uint32_t hello_wait_ms,
                   uint32_t retry_ms) const
    {
        if (!connected || !hello_pending || queue_count != 0) return false;
        if (retry_wait) return elapsed_ms(now_ms, retry_since_ms, retry_ms);
        return elapsed_ms(now_ms, connected_at_ms, hello_wait_ms);
    }

    void on_enqueue_failed(uint32_t now_ms)
    {
        retry_wait = true;
        retry_since_ms = now_ms;
    }

    void on_flush_succeeded()
    {
        retry_wait = false;
    }

    void on_hello_sent()
    {
        hello_pending = false;
        retry_wait = false;
    }
};

} // namespace logic

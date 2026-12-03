/* =========================================================
 * Module  : top_n (logic)
 * Purpose : Keep the N strongest items (by .rssi) out of any number
 *           offered, in a fixed array (no heap).
 * Why     : ble_scan::snapshot() tracks up to 48 devices but callers
 *           ask for fewer. Stopping at the limit kept the FIRST N in
 *           table order, so a stronger beacon later in the table could
 *           be missed (PR #39 review). Offering every candidate keeps
 *           the strongest N whatever the order.
 * Use     : TopN<Seen> top(out, max);
 *           for (...) top.offer(item);
 *           int n = top.finish();   // out[0..n) strongest first
 * ========================================================= */
#pragma once

#include <algorithm>

namespace logic {

template <typename T>   // T needs an 'rssi' member (bigger = stronger)
class TopN {
public:
    TopN(T* out, int max) : out_(out), max_(max > 0 ? max : 0) {}

    // Returns false if the item was not kept (list full of stronger ones).
    bool offer(const T& item)
    {
        if (n_ < max_) {
            out_[n_++] = item;
            return true;
        }
        if (n_ == 0) return false;                     // max == 0
        int w = 0;                                     // weakest kept so far
        for (int i = 1; i < n_; i++)
            if (out_[i].rssi < out_[w].rssi) w = i;
        if (!(item.rssi > out_[w].rssi)) return false;
        out_[w] = item;
        return true;
    }

    // Sort strongest first and return the count.
    int finish()
    {
        std::sort(out_, out_ + n_, [](const T& a, const T& b) { return a.rssi > b.rssi; });
        return n_;
    }

private:
    T*  out_;
    int max_;
    int n_ = 0;
};

} // namespace logic

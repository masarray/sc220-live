#pragma once
#include <atomic>
#include <cstdint>

namespace askp::live {
class CaptureSessionEpoch final
{
public:
    using Value = std::uint64_t;
    static_assert (std::atomic<Value>::is_always_lock_free,
                   "Capture epoch must not lock on the ASIO thread");
    Value request() const noexcept { return requested.load (std::memory_order_acquire); }
    void advance() noexcept { requested.fetch_add (1, std::memory_order_acq_rel); }
    void publish (Value value) noexcept { active.store (value, std::memory_order_release); }
    bool matches (Value value) const noexcept
    {
        return active.load (std::memory_order_acquire) == value && request() == value;
    }
private:
    std::atomic<Value> requested { 1 };
    std::atomic<Value> active { 0 };
};
} // namespace askp::live

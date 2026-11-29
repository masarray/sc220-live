#pragma once
#include <atomic>
#include <cstdint>

namespace askp::live {
// One atomic owns both admission and the reader count. No CAS retry, lock,
// allocation or wait in a reader. Only the control owner closes/reopens.
class RealtimeReadGate final
{
public:
    class Lease final
    {
    public:
        explicit Lease (RealtimeReadGate& gate) noexcept : owner (gate)
        {
            const auto previous = owner.state.fetch_add (1, std::memory_order_acq_rel);
            admitted = (previous & closedBit) == 0;
            if (! admitted)
                owner.state.fetch_sub (1, std::memory_order_release);
        }
        ~Lease()
        {
            if (admitted)
                owner.state.fetch_sub (1, std::memory_order_release);
        }
        explicit operator bool() const noexcept { return admitted; }
        Lease (const Lease&) = delete;
        Lease& operator= (const Lease&) = delete;
    private:
        RealtimeReadGate& owner;
        bool admitted = false;
    };

    void close() noexcept { state.fetch_or (closedBit, std::memory_order_acq_rel); }
    bool drained() const noexcept
    {
        return (state.load (std::memory_order_acquire) & countMask) == 0;
    }
    // Caller must finish reconfiguration before opening.
    void open() noexcept { state.fetch_and (countMask, std::memory_order_release); }

private:
    static constexpr std::uint32_t closedBit = std::uint32_t { 1 } << 31;
    static constexpr std::uint32_t countMask = closedBit - 1;
    static_assert (std::atomic<std::uint32_t>::is_always_lock_free,
                   "Audio admission must be lock-free");
    std::atomic<std::uint32_t> state { closedBit };
};
} // namespace askp::live

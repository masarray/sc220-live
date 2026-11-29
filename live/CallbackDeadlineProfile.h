#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace askp::live {

// One writer (audio callback), any number of status readers. Session-wide
// 1%-of-deadline bins; the overflow bin is reported conservatively as max.
// Snapshots are approximate under concurrent updates, never lock the writer.
class CallbackDeadlineProfile final
{
public:
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert (std::atomic<float>::is_always_lock_free);
    struct Snapshot { float p95 = 0, p99 = 0, maximum = 0; std::uint64_t count = 0; };

    CallbackDeadlineProfile() noexcept { reset(); }

    void reset() noexcept
    {
        for (auto& n : bins) n.store (0, std::memory_order_relaxed);
        maximum.store (0.0f, std::memory_order_relaxed);
    }

    void record (float percent) noexcept
    {
        if (! std::isfinite (percent) || percent < 0.0f) return;
        if (percent > maximum.load (std::memory_order_relaxed))
            maximum.store (percent, std::memory_order_relaxed);
        const auto bin = static_cast<std::size_t> (std::min (percent, 200.0f));
        bins[bin].fetch_add (1, std::memory_order_relaxed);
    }

    Snapshot snapshot() const noexcept
    {
        Snapshot result;
        std::array<std::uint64_t, 201> counts {};
        for (std::size_t i = 0; i < counts.size(); ++i)
        {
            counts[i] = bins[i].load (std::memory_order_relaxed);
            result.count += counts[i];
        }
        result.maximum = maximum.load (std::memory_order_relaxed);
        if (result.count == 0) return result;
        const auto percentile = [&] (std::uint64_t target) {
            std::uint64_t total = 0;
            for (std::size_t i = 0; i < counts.size(); ++i)
            {
                total += counts[i];
                if (total >= target)
                    return i == 200 ? result.maximum
                        : std::min (result.maximum, static_cast<float> (i + 1));
            }
            return result.maximum;
        };
        result.p95 = percentile (result.count - result.count / 20);
        result.p99 = percentile (result.count - result.count / 100);
        return result;
    }
private:
    std::array<std::atomic<std::uint64_t>, 201> bins {};
    std::atomic<float> maximum { 0.0f };
};

} // namespace askp::live

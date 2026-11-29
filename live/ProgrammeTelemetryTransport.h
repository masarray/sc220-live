#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace askp::live {

// SPSC, fixed storage after prepare. Device lifecycle must quiesce the sole
// producer before start/stop; the consumer never calls audio drivers or UI.
// The producer never waits, allocates, signals a kernel event or owns DSP.
class ProgrammeTelemetryTransport final
{
public:
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert (std::atomic<std::size_t>::is_always_lock_free);
    static_assert (std::atomic<bool>::is_always_lock_free);

    ~ProgrammeTelemetryTransport() { stop(); }
    ProgrammeTelemetryTransport() = default;
    ProgrammeTelemetryTransport (const ProgrammeTelemetryTransport&) = delete;
    ProgrammeTelemetryTransport& operator= (const ProgrammeTelemetryTransport&) = delete;

    template<typename Process>
    bool start (double sampleRate, int maxFrames, Process process) noexcept
    {
        stop();
        if (maxFrames <= 0 || ! std::isfinite (sampleRate) || sampleRate <= 0.0)
            return false;
        try
        {
            stride = static_cast<std::size_t> (maxFrames);
            // Approximately 250 ms at the prepared block size, at most 255
            // queued blocks. A variable smaller block uses fewer frames.
            const auto wanted = std::clamp (
                std::ceil (sampleRate * 0.25 / static_cast<double> (maxFrames)) + 1.0,
                4.0, 256.0);
            slots.resize (static_cast<std::size_t> (wanted));
            samples.resize (slots.size() * stride * 2);
            read.store (0, std::memory_order_relaxed);
            write.store (0, std::memory_order_relaxed);
            epoch.store (1, std::memory_order_relaxed);
            completedEpoch.store (0, std::memory_order_relaxed);
            dropped.store (0, std::memory_order_relaxed);
            stopRequested.store (false, std::memory_order_release);
            worker = std::thread ([this, process]() mutable {
                std::uint64_t previousEpoch = 0;
                while (! stopRequested.load (std::memory_order_acquire))
                {
                    const auto tail = read.load (std::memory_order_relaxed);
                    if (tail == write.load (std::memory_order_acquire))
                    {
                        std::this_thread::sleep_for (std::chrono::milliseconds (2));
                        continue;
                    }
                    const auto slot = slots[tail];
                    if (slot.epoch == epoch.load (std::memory_order_acquire))
                    {
                        auto* left = samples.data() + tail * stride * 2;
                        process (left, left + stride, slot.frames, previousEpoch != slot.epoch);
                        previousEpoch = slot.epoch;
                        completedEpoch.store (slot.epoch, std::memory_order_release);
                    }
                    read.store ((tail + 1) % slots.size(), std::memory_order_release);
                }
            });
#if defined(_WIN32)
            // Best effort only. Never elevate metering above normal work.
            // Native ASIO keeps its existing scheduling authority.
            ::SetThreadPriority (worker.native_handle(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
            active.store (true, std::memory_order_release);
            return true;
        }
        catch (...)
        {
            // Meter availability must never prevent the audio device opening.
            stop();
            return false;
        }
    }

    void stop() noexcept
    {
        active.store (false, std::memory_order_release);
        stopRequested.store (true, std::memory_order_release);
        if (worker.joinable()) worker.join();
        completedEpoch.store (0, std::memory_order_release);
    }

    bool push (const float* left, const float* right, int frames, bool reset) noexcept
    {
        if (! active.load (std::memory_order_acquire)) return false;
        if (reset) epoch.fetch_add (1, std::memory_order_acq_rel);
        const auto head = write.load (std::memory_order_relaxed);
        const auto next = (head + 1) % slots.size();
        if (frames <= 0 || static_cast<std::size_t> (frames) > stride
            || left == nullptr || right == nullptr
            || next == read.load (std::memory_order_acquire))
        {
            // Any missing block invalidates programme history. Never splice
            // separated samples into a supposedly continuous LUFS measurement.
            dropped.fetch_add (1, std::memory_order_relaxed);
            epoch.fetch_add (1, std::memory_order_acq_rel);
            return false;
        }
        auto* destination = samples.data() + head * stride * 2;
        const auto bytes = static_cast<std::size_t> (frames) * sizeof (float);
        std::memcpy (destination, left, bytes);
        std::memcpy (destination + stride, right, bytes);
        slots[head] = { frames, epoch.load (std::memory_order_relaxed) };
        write.store (next, std::memory_order_release);
        return true;
    }

    bool available() const noexcept { return active.load (std::memory_order_acquire); }
    std::uint64_t generation() const noexcept { return epoch.load (std::memory_order_acquire); }
    bool valid() const noexcept
    {
        return available() && completedEpoch.load (std::memory_order_acquire) == generation();
    }
    std::uint64_t droppedBlocks() const noexcept { return dropped.load (std::memory_order_relaxed); }

private:
    struct Slot { int frames = 0; std::uint64_t epoch = 0; };
    std::vector<Slot> slots;
    std::vector<float> samples;
    std::size_t stride = 0;
    alignas(64) std::atomic<std::size_t> write { 0 };
    alignas(64) std::atomic<std::size_t> read { 0 };
    std::atomic<std::uint64_t> epoch { 1 }, completedEpoch { 0 }, dropped { 0 };
    std::atomic<bool> active { false }, stopRequested { true };
    std::thread worker;
};

} // namespace askp::live

#include "live/ProgrammeTelemetryTransport.h"
#include "live/CallbackDeadlineProfile.h"
#include <array>
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

namespace {
using namespace std::chrono_literals;
template<typename Predicate> bool waitFor (Predicate predicate)
{
    const auto end = std::chrono::steady_clock::now() + 5s;
    do
    {
        if (predicate()) return true;
        std::this_thread::sleep_for (1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
}
}

int main()
{
    using namespace askp::live;
    CallbackDeadlineProfile profile;
    for (int i = 1; i <= 100; ++i) profile.record (static_cast<float> (i));
    auto s = profile.snapshot();
    if (s.count != 100 || s.p95 != 96 || s.p99 != 100 || s.maximum != 100) return 1;
    profile.record (275.0f);
    s = profile.snapshot();
    if (s.maximum != 275 || s.count != 101) return 2;
    profile.reset();
    if (profile.snapshot().count != 0) return 3;

    ProgrammeTelemetryTransport transport;
    std::atomic<bool> hold { false }, entered { false }, error { false };
    std::atomic<int> processed { 0 }, resets { 0 };
    std::array<float, 256> left {}, right {};
    for (int i = 0; i < 256; ++i)
    {
        left[static_cast<std::size_t> (i)] = static_cast<float> (i);
        right[static_cast<std::size_t> (i)] = -left[static_cast<std::size_t> (i)];
    }
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        processed.store (0); resets.store (0); entered.store (false); hold.store (false);
        if (! transport.start (rate, 256, [&] (float* l, float* r, int n, bool reset) noexcept {
            entered.store (true);
            while (hold.load()) std::this_thread::sleep_for (1ms);
            for (int i = 0; i < n; ++i)
                if (l[i] != static_cast<float> (i) || r[i] != -l[i]) error.store (true);
            if (reset) ++resets;
            ++processed;
        })) return 4;
        if (! transport.push (left.data(), right.data(), 64, false)
            || ! waitFor ([&] { return transport.valid(); }) || resets.load() != 1) return 5;
        for (int i = 0; i < 600; ++i)
        {
            const int n = i % 3 == 0 ? 64 : i % 3 == 1 ? 128 : 256;
            const int before = processed.load();
            if (! transport.push (left.data(), right.data(), n, false)
                || ! waitFor ([&] { return processed.load() > before; })) return 6;
        }
        // Block the consumer deliberately: overflow must return immediately,
        // invalidate history, then recover only from the new epoch.
        hold.store (true); entered.store (false);
        if (! transport.push (left.data(), right.data(), 256, false)
            || ! waitFor ([&] { return entered.load(); }))
        { hold.store (false); return 7; }
        for (int i = 0; i < 300; ++i)
            transport.push (left.data(), right.data(), 256, false);
        const bool overflow = transport.droppedBlocks() > 0 && ! transport.valid();
        hold.store (false);
        if (! overflow) return 8;
        // A reset packet after the backlog drains becomes the sole new epoch.
        if (! waitFor ([&] {
                return transport.push (left.data(), right.data(), 127, true);
            }) || ! waitFor ([&] { return transport.valid(); })
            || resets.load() < 2 || error.load()) return 9;
        transport.stop();
        if (transport.available() || transport.valid()
            || transport.push (left.data(), right.data(), 64, false)) return 10;
    }

    // Independent fast producer stress: unique sequence and varying payloads
    // detect stale/reordered/reused slots, not just identical stereo samples.
    std::atomic<int> last { 0 };
    std::atomic<int> observed { 0 };
    std::atomic<int> firstOrderId { 0 }, firstPayloadId { 0 }, firstPrevious { 0 };
    error.store (false);
    if (! transport.start (48000.0, 256, [&] (float* l, float* r, int n, bool reset) noexcept {
        const int id = static_cast<int> (l[0]);
        const int prev = last.load (std::memory_order_relaxed);
        if (id <= prev || (! reset && id != prev + 1))
        {
            if (firstOrderId.load() == 0) { firstPrevious.store(prev); firstOrderId.store(id); }
            error.store (true);
        }
        for (int i = 0; i < n; ++i)
            if (l[i] != static_cast<float> (id) + 0.25f * i || r[i] != -l[i])
            {
                if (firstPayloadId.load() == 0) firstPayloadId.store(id);
                error.store (true);
            }
        last.store (id);
        ++observed;
    })) return 11;
    constexpr int attempts = 100000;
    for (int id = 1; id <= attempts; ++id)
    {
        const int n = 64 + id % 193;
        for (int i = 0; i < n; ++i)
        {
            left[static_cast<std::size_t> (i)] = static_cast<float> (id) + 0.25f * i;
            right[static_cast<std::size_t> (i)] = -left[static_cast<std::size_t> (i)];
        }
        transport.push (left.data(), right.data(), n, false);
        if (id % 100 == 0) std::this_thread::sleep_for (1ms);
    }
    left[0] = attempts + 1.0f;
    right[0] = -left[0];
    const bool finalEnqueued = waitFor ([&] { return transport.push (left.data(), right.data(), 1, true); });
    const bool finalObserved = finalEnqueued && waitFor ([&] { return transport.valid() && last.load() == attempts + 1; });
    const bool passed = finalObserved && observed.load() >= 2 && !error.load();
    if (!passed)
    {
        std::cerr << "P22 STRESS FAILURE: finalEnqueued=" << finalEnqueued
                  << " finalObserved=" << finalObserved << " last=" << last.load()
                  << " observed=" << observed.load() << " dropped=" << transport.droppedBlocks()
                  << " generation=" << transport.generation() << " valid=" << transport.valid()
                  << " firstOrderId=" << firstOrderId.load() << " previous=" << firstPrevious.load()
                  << " firstPayloadId=" << firstPayloadId.load() << " error=" << error.load() << '\n';
        return 12;
    }
    transport.stop();
    std::cout << "PASS: P22 callback histogram + stereo SPSC variable blocks, overflow, reset, restart, 100000 stress attempts\n";
    return 0;
}

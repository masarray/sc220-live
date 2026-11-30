#include "MonitorOutputClient.h"
#include "RealtimeReadGate.h"
#include "CaptureSessionEpoch.h"
#include "AsioRecoveryPolicy.h"
#include "RealtimeSlotPublication.h"
#include "AdaptiveClockController.h"
#include <atomic>
#include <thread>
#include <juce_core/juce_core.h>
#include <iostream>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

int main()
{
    using Client = askp::live::MonitorOutputClient;
    Client aux (Client::EndpointPolicy::physicalOnly);
    Client broadcast (Client::EndpointPolicy::virtualCableOnly);
    auto check = [] (bool condition, const char* message)
    {
        if (! condition) { std::cerr << "FAIL: " << message << '\n'; return false; }
        return true;
    };
    bool ok = true;
    {
        using Gate = askp::live::EndpointInterlock;
        Gate gate;
        Gate::Lease capture, monitor;
        ok &= check (capture.acquire (&gate, Gate::Role::capture, L"device-A")
                     && ! monitor.acquire (&gate, Gate::Role::aux, L"device-A")
                     && monitor.acquire (&gate, Gate::Role::aux, L"device-B"),
                     "P25 actual endpoint mutual exclusion");
        monitor.reset();
        capture.reset();
        ok &= check (monitor.acquire (&gate, Gate::Role::aux, L"device-A")
                     && ! capture.acquire (&gate, Gate::Role::capture, L"device-A"),
                     "P25 reconnect identity lease blocks either peer");
        monitor.reset();
        ok &= check (capture.acquire (&gate, Gate::Role::capture, L"device-A"),
                     "P25 endpoint released after native close");
    }
    // One hour virtual time at each clock offset. Model occupancy with
    // fractional frames and bounded observation jitter, no hardware claims.
    for (double drift : { -1000.0, -500.0, -100.0, 0.0, 100.0, 500.0, 1000.0 })
    {
        askp::live::AdaptiveClockController servo;
        double fill = 2400.0, correction = 0.0;
        bool bounded = true;
        for (int n = 0; n < 360000; ++n)
        {
            correction = servo.update (n * 10.0,
                static_cast<int> (fill + std::sin (n * 0.17) * 96.0), 2400, true);
            fill += 480.0 * ((1.0 + drift * 1.0e-6)
                             / (1.0 + correction * 1.0e-6) - 1.0);
            bounded = bounded && std::abs (correction) <= 1500.000001
                      && fill > 480.0 && fill < 5760.0;
            if (n >= 330000) bounded = bounded && fill > 2100.0 && fill < 2700.0;
        }
        ok &= check (bounded && std::abs (correction - drift) < 120.0,
                     "P21 adaptive queue bounded and converged at simulated drift");
        ok &= check (servo.update (3600000.0, 2400, 2400, false) == 0.0,
                     "P21 inactive capture resets servo");
    }
    askp::live::AdaptiveClockController slew;
    ok &= check (slew.update (0, 5000, 2400, true) == 0.0
                 && slew.update (100, 5000, 2400, true) <= 20.00001
                 && slew.update (1000, 5000, 2400, true) == 0.0,
                 "P21 bounded slew and long gap reset");
    // Actual JUCE interpolator (not a queue model): continuous input must
    // produce the same samples when split into irregular output blocks.
    // Stereo correlation and consumed-input accounting are checked.
    for (double sourceRate : { 44100.0, 48000.0, 96000.0 })
        for (double outputRate : { 44100.0, 48000.0, 96000.0 })
            for (double ppm : { -1500.0, 0.0, 1500.0 })
            {
                const double ratio = sourceRate / outputRate * (1.0 + ppm * 1.0e-6);
                constexpr int count = 8192;
                const int inputCount = static_cast<int> (std::ceil (count * ratio)) + 32;
                std::vector<float> input (inputCount), right (inputCount);
                std::vector<float> reference (count), split (count), splitRight (count);
                for (int i = 0; i < inputCount; ++i)
                {
                    input[i] = static_cast<float> (0.4 * std::sin (i * 0.07));
                    right[i] = -0.5f * input[i];
                }
                juce::LagrangeInterpolator whole, left, stereo;
                const int wholeUsed = whole.process (ratio, input.data(), reference.data(),
                    count, inputCount, 0);
                int position = 0, used = 0;
                bool valid = true;
                constexpr int blocks[] = { 1, 17, 64, 128, 256, 511 };
                for (int i = 0; position < count; ++i)
                {
                    const int frames = std::min (blocks[i % 6], count - position);
                    const int available = std::min (inputCount - used,
                        static_cast<int> (std::ceil (frames * ratio)) + 12);
                    const int l = left.process (ratio, input.data() + used,
                        split.data() + position, frames, available, 0);
                    const int r = stereo.process (ratio, right.data() + used,
                        splitRight.data() + position, frames, available, 0);
                    if (l != r || l < 0 || l > available) { valid = false; break; }
                    used += l;
                    position += frames;
                }
                valid = valid && used == wholeUsed && position == count;
                for (int i = 0; valid && i < count; ++i)
                    valid = std::isfinite (split[i]) && std::isfinite (splitRight[i])
                        && std::abs (split[i] - reference[i]) < 1.0e-6f
                        && std::abs (splitRight[i] + 0.5f * split[i]) < 1.0e-6f;
                ok &= check (valid, "P21 multirate bounded stereo SRC block continuity");
            }
    // Exact publication primitive, with forced old-reader overlap.
    askp::live::RealtimeSlotPublication<int> published;
    int oldValue = 11, newValue = 22;
    published.publish (&oldValue);
    {
        askp::live::RealtimeSlotPublication<int>::Lease oldReader (published);
        published.publish (&newValue);
        ok &= check (! published.drained() && oldReader.get() == &oldValue,
                     "Old processor remains owned while its callback reads it");
        askp::live::RealtimeSlotPublication<int>::Lease newReader (published);
        ok &= check (newReader.get() == &newValue, "New callback sees complete replacement");
    }
    ok &= check (published.drained(), "Retirement safe after readers release");
    published.publish (nullptr);
    {
        askp::live::RealtimeSlotPublication<int>::Lease dry (published);
        ok &= check (dry.get() == nullptr, "Removal publishes dry passthrough");
    }
    // Concurrent publish/reclaim of real heap storage; no destruction while
    // the audio reader may still hold its snapshot.
    std::atomic<bool> slotStop { false }, slotBad { false };
    auto owned = std::make_unique<int> (12345);
    published.publish (owned.get());
    std::thread slotReader ([&]
    {
        while (! slotStop.load())
        {
            askp::live::RealtimeSlotPublication<int>::Lease read (published);
            if (read.get() && *read.get() != 12345) slotBad.store (true);
        }
    });
    for (int n = 0; n < 10000; ++n)
    {
        auto replacement = std::make_unique<int> (12345);
        published.publish (replacement.get());
        while (! published.drained()) std::this_thread::yield(); // test control only
        owned = std::move (replacement);
    }
    slotStop.store (true);
    slotReader.join();
    published.publish (nullptr);
    ok &= check (! slotBad.load(), "Concurrent publication preserves reader storage");
    using Recovery = askp::live::AsioRecoveryPolicy;
    using Action = Recovery::Action;
    Recovery recovery;
    recovery.reset (0.0, 0);
    ok &= check (recovery.tick (500, 1, true, false) == Action::none, "Healthy callback");
    ok &= check (recovery.tick (3000, 2, true, false) == Action::none, "Slow timer, callback progressed");
    ok &= check (recovery.tick (5500, 2, true, false) == Action::none, "Transient stall grace");
    ok &= check (recovery.tick (6000, 2, true, true) == Action::callbackBusy, "Do not close hung callback");
    ok &= check (recovery.tick (6500, 2, false, false) == Action::reopen, "Recover disconnected ASIO");
    recovery.attempted (7000, 2);
    ok &= check (recovery.tick (7500, 2, false, false) == Action::none, "Reopen grace");
    ok &= check (recovery.tick (10000, 2, false, false) == Action::reopen, "Retry missing device");
    recovery.attempted (10500, 2);
    ok &= check (! recovery.observedProgress(), "Reopen alone is not callback recovery");
    ok &= check (recovery.tick (11000, 3, true, false) == Action::none
                 && recovery.observedProgress(), "Recovered callback");
    ok &= check (recovery.tick (11500, 4, true, false) == Action::none, "No unnecessary restart");
    recovery.requestNow (11500);
    ok &= check (recovery.tick (11500, 4, true, true) == Action::callbackBusy, "Manual restart defers active callback");
    ok &= check (recovery.tick (12000, 5, true, false) == Action::reopen, "Manual request uses same policy");
    // Verify exact production admission gate with a real racing reader.
    askp::live::RealtimeReadGate gate;
    {
        askp::live::RealtimeReadGate::Lease denied (gate);
        ok &= check (! static_cast<bool> (denied), "Gate starts closed");
    }
    gate.open();
    {
        askp::live::RealtimeReadGate::Lease held (gate);
        gate.close();
        ok &= check (static_cast<bool> (held) && ! gate.drained(),
                     "A live reader prevents destructive reconfiguration");
        askp::live::RealtimeReadGate::Lease denied (gate);
        ok &= check (! static_cast<bool> (denied), "Closed gate rejects late readers");
    }
    ok &= check (gate.drained(), "Last reader releases lifecycle gate");
    std::atomic<bool> stop { false }, overlap { false };
    std::atomic<int> active { 0 };
    std::thread reader ([&]
    {
        while (! stop.load())
        {
            askp::live::RealtimeReadGate::Lease lease (gate);
            if (lease)
            {
                active.fetch_add (1);
                std::this_thread::yield();
                active.fetch_sub (1);
            }
        }
    });
    for (int i = 0; i < 10000; ++i)
    {
        gate.open();
        gate.close();
        while (! gate.drained()) std::this_thread::yield();
        if (active.load() != 0) overlap.store (true);
    }
    stop.store (true);
    reader.join();
    ok &= check (! overlap.load(), "No admitted reader overlaps closed/drained reset window");
    // Actual production session epoch, not a model. A delayed publication
    // for a superseded endpoint must never make that endpoint current again.
    askp::live::CaptureSessionEpoch epoch;
    const auto first = epoch.request();
    ok &= check (! epoch.matches (first), "Unopened capture epoch is not readable");
    epoch.publish (first);
    ok &= check (epoch.matches (first), "Opened capture epoch is readable");
    epoch.advance();
    const auto second = epoch.request();
    epoch.publish (first);
    ok &= check (! epoch.matches (first) && ! epoch.matches (second),
                 "Late old publication cannot resurrect obsolete capture");
    epoch.publish (second);
    ok &= check (epoch.matches (second), "Current session becomes readable");
    for (int i = 0; i < 10000; ++i)
    {
        const auto previous = epoch.request();
        epoch.advance();
        epoch.publish (previous);
        if (epoch.matches (previous) || epoch.matches (epoch.request()))
            ok &= check (false, "Superseded capture is not readable");
        epoch.publish (epoch.request());
    }
    ok &= check (aux.acceptsEndpoint ("Speakers (Recording Tech SC220)"),
                 "Aux should accept physical speakers");
    ok &= check (! aux.acceptsEndpoint ("CABLE Input (VB-Audio Virtual Cable)"),
                 "Aux must never select the streaming cable");
    ok &= check (broadcast.acceptsEndpoint ("CABLE Input (VB-Audio Virtual Cable)"),
                 "Broadcast accepts the VB-CABLE playback sink");
    ok &= check (broadcast.acceptsEndpoint ("Voicemeeter Input (VB-Audio)"),
                 "Broadcast accepts a virtual playback sink");
    ok &= check (! broadcast.acceptsEndpoint ("CABLE Output (VB-Audio Virtual Cable)"),
                 "Broadcast rejects the recording/source endpoint");
    ok &= check (! broadcast.acceptsEndpoint ("Speakers (Recording Tech SC220)"),
                 "Broadcast cannot seize the ASIO physical headphones");
    ok &= check (aux.isMuted(), "Optional auxiliary monitor defaults muted");
    ok &= check (! broadcast.isMuted(), "Broadcast is not silently muted by auxiliary default");

    broadcast.prepareSource (48000.0, 256);
    juce::AudioBuffer<float> programme (2, 256);
    programme.clear();
    // No virtual cable or audio device is required for this deterministic
    // source/policy regression. An unattached FIFO push is a nonblocking no-op.
    for (int i = 0; i < 1000; ++i)
        broadcast.push (programme, 256);
    ok &= check (broadcast.getStatus().sourceSampleRate == 48000.0,
                 "Broadcast must retain the ASIO source clock");
    if (ok) std::cout << "PASS: SC220 independent ASIO/WASAPI endpoint policies and offline source\n";
    return ok ? 0 : 1;
}

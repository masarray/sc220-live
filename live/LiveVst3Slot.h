#pragma once
#include "InputVst3Rack.h"
#include "RealtimeSlotPublication.h"
#include <cmath>
#include <cstdint>

namespace askp::live {
// Control methods are serialized; processor creation, publication and
// reclamation belong to the message thread. Device prepare/release follow
// JUCE's stopped-stream lifecycle and share the control lock, never DSP.
class LiveVst3Slot final
{
    struct State
    {
        ~State() { rack.release(); }
        InputVst3Rack rack;
        std::uint64_t generation = 0;
    };
public:
    using PreparedInstance = InputVst3Rack::PreparedInstance;
    bool install (PreparedInstance candidate, double rate, int block, bool initiallyBypassed = false)
    {
        const juce::ScopedLock lock (control);
        collectLocked();
        if (! canReplaceLocked())
        {
            if (candidate) candidate->releaseResources();
            return false;
        }
        auto next = std::make_unique<State>();
        next->rack.install (std::move (candidate), rate, block, initiallyBypassed);
        next->generation = ++generation;
        replaceLocked (std::move (next));
        return true;
    }
    bool clear()
    {
        const juce::ScopedLock lock (control);
        collectLocked();
        if (! canReplaceLocked()) return false;
        replaceLocked (nullptr);
        return true;
    }
    void collectRetired()
    {
        const juce::ScopedLock lock (control);
        collectLocked();
        // Refresh only the published/current state; a retired reader cannot
        // overwrite the new slot's latency telemetry.
        latency.store (current ? current->rack.getLatencySamples() : 0, std::memory_order_relaxed);
    }
    void prepare (double rate, int block)
    {
        const juce::ScopedLock lock (control);
        // JUCE has stopped processing before device format reconfiguration.
        rampLength = juce::jmax (1, juce::roundToInt (rate * 0.005));
        seenGeneration = 0;
        havePrevious = false;
        remaining = 0;
        if (current)
        {
            current->rack.prepare (rate, block);
            latency.store (current->rack.getLatencySamples(), std::memory_order_relaxed);
        }
    }
    void release()
    {
        const juce::ScopedLock lock (control);
        if (current) current->rack.release();
        latency.store (0, std::memory_order_relaxed);
    }
    bool isLoaded() const noexcept
    {
        const juce::ScopedLock lock (control);
        return current && current->rack.isLoaded();
    }
    bool isBypassed() const noexcept
    {
        const juce::ScopedLock lock (control);
        return current && current->rack.isBypassed();
    }
    void setBypassed (bool value) noexcept
    {
        const juce::ScopedLock lock (control);
        if (current) current->rack.setBypassed (value);
    }
    juce::String getName() const
    {
        const juce::ScopedLock lock (control);
        return current ? current->rack.getName() : juce::String();
    }
    // Borrowed by the message-thread editor. Replacement is refused while
    // an editor is attached, and the existing GUI closes the slot window first.
    juce::AudioPluginInstance* getProcessor() const noexcept
    {
        const juce::ScopedLock lock (control);
        return current ? current->rack.getProcessor() : nullptr;
    }
    int getLatencySamples() const noexcept { return latency.load (std::memory_order_relaxed); }

    void process (juce::AudioBuffer<float>& block, juce::MidiBuffer& midi) noexcept
    {
        RealtimeSlotPublication<State>::Lease lease (publication);
        auto* state = lease.get();
        if (block.getNumChannels() != 2 || block.getNumSamples() <= 0) return;
        if (state) state->rack.process (block, midi);
        const auto currentGeneration = state ? state->generation : 0;
        auto* l = block.getWritePointer (0);
        auto* r = block.getWritePointer (1);
        if (currentGeneration != seenGeneration)
        {
            seenGeneration = currentGeneration;
            // Single-path de-click, not a dual-plugin crossfade. Limit the
            // correction to normal signal range; no new latency or DSP pass.
            if (havePrevious)
            {
                correctionL = juce::jlimit (-2.0f, 2.0f, previousL - finite (l[0]));
                correctionR = juce::jlimit (-2.0f, 2.0f, previousR - finite (r[0]));
                remaining = rampLength;
            }
        }
        const int n = juce::jmin (remaining, block.getNumSamples());
        for (int i = 0; i < n; ++i)
        {
            const float weight = static_cast<float> (remaining--) / static_cast<float> (rampLength);
            l[i] = finite (l[i]) + correctionL * weight;
            r[i] = finite (r[i]) + correctionR * weight;
        }
        previousL = finite (l[block.getNumSamples() - 1]);
        previousR = finite (r[block.getNumSamples() - 1]);
        havePrevious = true;
    }
private:
    static float finite (float x) noexcept { return std::isfinite (x) ? x : 0.0f; }
    bool canReplaceLocked() const
    {
        if (retired) return false; // Bounded ownership: one retired state.
        auto* processor = current ? current->rack.getProcessor() : nullptr;
        return processor == nullptr || processor->getActiveEditor() == nullptr;
    }
    void replaceLocked (std::unique_ptr<State> next)
    {
        // Snapshot processor metadata before publishing a runnable state.
        const int nextLatency = next ? next->rack.getLatencySamples() : 0;
        retired = std::move (current);
        current = std::move (next);
        publication.publish (current.get());
        latency.store (nextLatency, std::memory_order_relaxed);
        collectLocked();
    }
    void collectLocked()
    {
        if (retired && publication.drained())
            retired.reset(); // No audio-thread destruction or releaseResources.
    }

    mutable juce::CriticalSection control;
    std::unique_ptr<State> current, retired;
    RealtimeSlotPublication<State> publication;
    std::atomic<int> latency { 0 };
    std::uint64_t generation = 0; // control-only
    std::uint64_t seenGeneration = 0; // audio-only during active stream
    int rampLength = 240, remaining = 0;
    float previousL = 0.0f, previousR = 0.0f, correctionL = 0.0f, correctionR = 0.0f;
    bool havePrevious = false;
};
}

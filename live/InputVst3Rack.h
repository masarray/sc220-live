#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>

namespace askp::live {

// A single user-selected, zero-added-host-latency stereo VST3 voice insert.
// Creation/preparation and retirement run on the message thread; the caller
// must quiesce audio callbacks before install()/clear() or device preparation.
// process() uses only preallocated memory and never acquires a host lock.
class InputVst3Rack final : private juce::AudioProcessorListener
{
public:
    InputVst3Rack() = default;
    ~InputVst3Rack() override { release(); }
    using PreparedInstance = std::unique_ptr<juce::AudioPluginInstance>;
    static juce::String createPrepared (const juce::File& file, double sampleRate,
                                        int blockSize, PreparedInstance& result,
                                        const int* expectedUid = nullptr);
    void install (PreparedInstance prepared, double sampleRate, int maximumBlockSize,
                  bool initiallyBypassed = false);
    void clear();
    void prepare (double sampleRate, int maximumBlockSize);
    void release();
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&) noexcept;
    void setBypassed (bool value) noexcept { bypassed.store (value, std::memory_order_release); }
    bool isBypassed() const noexcept { return bypassed.load (std::memory_order_acquire); }
    bool isLoaded() const noexcept { return instance != nullptr; }
    juce::String getName() const
    {
        return latencyRejected.load (std::memory_order_relaxed) ? name + " [LATENCY]" : name;
    }
    // The vendor latency property itself is not atomic in JUCE 8.0.14.
    // Publish only our effective, callback-owned alignment latency here.
    int getLatencySamples() const noexcept { return effectiveLatency.load (std::memory_order_relaxed); }
    juce::AudioPluginInstance* getProcessor() const noexcept { return instance.get(); }
private:
    void allocateDryAlignment (double sampleRate, int maximumBlockSize);
    void appendZeroLatencyHistory (int samples) noexcept;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    static bool validLatency (int n) noexcept { return n >= 0 && n <= maximumAcceptedPluginLatency; }
    PreparedInstance instance;
    juce::String name;
    std::atomic<bool> bypassed { false };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassMix;
    juce::AudioBuffer<float> originalDry;
    juce::AudioBuffer<float> delayAlignedDry;
    int dryDelayPosition = 0;
    int dryDelaySamples = 0;
    int wetWarmupRemaining = 0; // Audio-owned; initialized while stopped.
    bool prepared = false;
    bool listening = false; // Stopped-stream/control lifecycle only.
    static_assert (std::atomic<int>::is_always_lock_free);
    std::atomic<int> reportedLatency { 0 }, effectiveLatency { 0 };
    std::atomic<bool> latencyRejected { false };

    static constexpr int maximumAcceptedPluginLatency = 8192;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InputVst3Rack)
};
} // namespace askp::live

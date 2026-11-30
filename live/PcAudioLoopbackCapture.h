#pragma once

#include "RealtimeReadGate.h"
#include "CaptureSessionEpoch.h"
#include "EndpointInterlock.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace askp::live {

// Captures a selected Windows render endpoint through WASAPI loopback and
// exposes a realtime-safe stereo FIFO to the main audio graph. The COM/WASAPI
// client lives entirely on its own secondary worker thread; the audio callback
// only reads already-converted float samples from the lock-free FIFO.
class PcAudioLoopbackCapture final : private juce::Thread
{
public:
    struct EndpointInfo
    {
        juce::String id;
        juce::String name;
        bool isDefault = false;
    };

    static constexpr const char* systemDefaultLabel = "SYSTEM DEFAULT";

    explicit PcAudioLoopbackCapture (EndpointInterlock* interlock = nullptr);
    ~PcAudioLoopbackCapture() override;

    void prepare (double targetSampleRate, int fifoDurationMs = 1200,
                  juce::String excludedPrimaryPlayback = {});
    bool start();
    void stop();
    void setCaptureEnabled (bool enabled) noexcept;

    static std::vector<EndpointInfo> availableEndpoints();
    static bool endpointNamesMatch (const juce::String& first,
                                    const juce::String& second) noexcept;
    static bool isUnsafeVirtualEndpoint (const juce::String& name) noexcept;
    static bool endpointWouldConflict (const juce::String& requestedEndpoint,
                                       const juce::String& streamOutput);

    // Selection is retained across prepare/start cycles. An empty name or the
    // SYSTEM DEFAULT label follows the current Windows console render endpoint.
    juce::String selectEndpoint (const juce::String& name);
    juce::String requestedEndpointName() const;
    juce::String selectedEndpointName() const;
    juce::String selectedEndpointId() const;

    int read (juce::AudioBuffer<float>& destination, int numSamples) noexcept;

    bool isRunning() const noexcept { return running.load(); }
    double sourceSampleRate() const noexcept { return captureSampleRate.load(); }
    float peakDbL() const noexcept { return peakL.load(); }
    float peakDbR() const noexcept { return peakR.load(); }
    bool isPrimed() const noexcept { return capturePrimed.load (std::memory_order_acquire); }
    double driftCorrectionPpm() const noexcept { return currentDriftPpm.load (std::memory_order_relaxed); }
    int underflows() const noexcept { return underflowCount.load(); }
    int overflows() const noexcept { return overflowCount.load(); }
    int bufferedSamples() const noexcept
    {
        RealtimeReadGate::Lease lease (readGate);
        return lease ? fifo.getNumReady() : 0;
    }
    juce::String lastError() const;

private:
    void run() override;
    void captureOnce();
    void setError (juce::String message);
    void push (const float* left, const float* right, int numSamples) noexcept;

    EndpointInterlock* const endpointInterlock;
    mutable RealtimeReadGate readGate;
    bool preparedForCapture = false; // Serialized control/lifecycle owner.
    std::atomic<bool> discardRequested { false };
    std::atomic<bool> capturePrimed { false };
    std::atomic<bool> driftResetRequested { false };
    std::atomic<double> currentDriftPpm { 0.0 };
    std::atomic<int> consumerBlockFrames { 0 };
    // Selection is a control-to-worker mailbox. The generation makes an
    // obsolete COM session retire itself without stopping the ASIO graph.
    CaptureSessionEpoch endpointGeneration;
    std::atomic<bool> captureEnabled { false };
    juce::String excludedPrimaryPlayback; // Set before worker start, immutable during session.
    juce::AudioBuffer<float> ringBuffer;
    juce::AbstractFifo fifo { 1 };
    std::atomic<double> targetRate { 48000.0 };
    std::atomic<double> captureSampleRate { 0.0 };
    std::atomic<bool> running { false };
    std::atomic<float> peakL { -120.0f };
    std::atomic<float> peakR { -120.0f };
    std::atomic<int> underflowCount { 0 };
    std::atomic<int> overflowCount { 0 };

    mutable juce::CriticalSection endpointLock;
    juce::String requestedEndpointId;
    juce::String requestedEndpointFriendlyName;
    juce::String activeEndpointId;
    juce::String activeEndpointFriendlyName;

    mutable juce::CriticalSection errorLock;
    juce::String errorMessage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PcAudioLoopbackCapture)
};

} // namespace askp::live

#pragma once

#include "MusicalNoiseClean.h"
#include "EnhancerEngineBridge.h"
#include "InputVst3Rack.h"
#include "LiveVst3Slot.h"
#include "SmartPleasantPresence.h"
#include "MonitorOutputClient.h"
#include "PcAudioLoopbackCapture.h"
#include "ProgrammeLoudnessIntegrator.h"
#include "ProgrammeTelemetryTransport.h"
#include "CallbackDeadlineProfile.h"
#include "FxSessionState.h"
#include "HardwareQualificationTrace.h"
#include <functional>
#include "AsioRecoveryPolicy.h"
#include <juce_events/juce_events.h>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <array>
#include <memory>

namespace askp::live {

class LiveAudioEngine final : public juce::AudioIODeviceCallback,
                              private juce::ChangeListener,
                              private juce::Timer
{
public:
    enum class MonitorSource
    {
        program = 0,
        musicCue = 1
    };

    struct Status
    {
        bool running = false;
        bool deviceOpen = false;
        int asioRecoveryAttempts = 0;
        bool asioRecoveryPending = false;
        bool asioCallbackBusy = false;
        bool outputIsVirtualCable = false;
        double sampleRate = 0.0;
        int bufferSize = 0;
        float cpuPercent = 0.0f;
        float callbackPeakPercent = 0.0f;
        int callbackDeadlineMisses = 0; // Observed callback duration >= buffer time.
        float callbackP95Percent = 0.0f, callbackP99Percent = 0.0f, callbackMaximumPercent = 0.0f;
        std::uint64_t callbackProfileSamples = 0, telemetryDroppedBlocks = 0;
        bool telemetryAvailable = false, telemetryValid = false;
        float inputPeakDbL = -120.0f;
        float inputPeakDbR = -120.0f;
        float pcPeakDbL = -120.0f;
        float pcPeakDbR = -120.0f;
        float outputPeakDbL = -120.0f;
        float outputPeakDbR = -120.0f;
        float gainReductionDb = 0.0f;
        float voiceGainReductionDb = 0.0f;
        float musicGainReductionDb = 0.0f;
        float masterGainReductionDb = 0.0f;
        float pleasantMidHighReductionDb = 0.0f;
        float deEssReductionDb = 0.0f;
        float expanderReductionDb = 0.0f;
        float duckGainDb = 0.0f;
        float loudnessLufs = -120.0f;
        float truePeakDbtp = -120.0f;
        float loudnessElapsedSeconds = 0.0f;
        bool loudnessReady = false;
        bool pcLoopbackRunning = false;
        bool pcAudioLoopBlocked = false;
        bool pcCapturePrimed = false;
        double pcCaptureDriftPpm = 0.0;
        int pcCaptureBufferedSamples = 0;
        int pcUnderflows = 0;
        int pcOverflows = 0;
        bool broadcastRunning = false;
        bool broadcastPrimed = false;
        int broadcastUnderflows = 0;
        int broadcastOverflows = 0;
        juce::String broadcastDevice;
        juce::String broadcastError;
        bool monitorRunning = false;
        bool monitorPrimed = false;
        int monitorBufferedSamples = 0;
        int monitorUnderflows = 0;
        int monitorOverflows = 0;
        int dropouts = 0;
        unsigned int visualDrops = 0;
        int totalLatencySamples = 0;
        int voiceLatencySamples = 0;
        int musicDspLatencySamples = 0;
        juce::String inputDevice;
        juce::String outputDevice;
        juce::String pcAudioDevice;
        juce::String pcAudioEndpointId;
        juce::String pcAudioError;
        juce::String monitorDevice;
        juce::String monitorError;
        juce::String lastError;
    };

    LiveAudioEngine();
    ~LiveAudioEngine() override;

    bool initialise (const juce::XmlElement* savedDeviceState = nullptr,
                     const juce::XmlElement* savedFx = nullptr,
                     std::function<void()> restoreSignature = {});
    // Only called during final application shutdown, after closing FX editors.
    std::unique_ptr<juce::XmlElement> captureFxSessionForShutdown();
    juce::String getMissingChannelFxName (int channel, int slot) const;
    juce::String retryChannelFx (int channel, int slot);
    void shutdown();

    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }
    // DAW-style serial insert rack: voice=0 / PC Music=1; slots 0..2.
    // Processor creation and retirement stay on the UI thread; no callback locks.
    static constexpr int fxSlotsPerChannel = 3;
    juce::String loadChannelFx (int channel, int slot, const juce::File&);
    // Audited, immutable sibling plugin catalogue: only known bundle names
    // below our own portable Plugins/ directory; no system-wide VST3 scan.
    juce::File getBundledFxFile (const juce::String& pluginName) const;
    bool removeChannelFx (int channel, int slot);
    void setChannelFxBypassed (int channel, int slot, bool bypass) noexcept;
    bool isChannelFxBypassed (int channel, int slot) const noexcept;
    bool hasChannelFx (int channel, int slot) const noexcept;
    juce::String getChannelFxName (int channel, int slot) const;
    juce::AudioPluginInstance* getChannelFxProcessor (int channel, int slot) const noexcept;

    // Keep legacy voice-FX API functional for existing code and generated UI.
    // UI/message-thread only; the callback is detached during a plugin swap.
    juce::String loadVoiceVst3 (const juce::File& pluginFile);
    void removeVoiceVst3();
    void setVoiceVst3Bypassed (bool bypass) noexcept { voiceVst3.setBypassed (bypass); }
    bool isVoiceVst3Bypassed() const noexcept { return voiceVst3.isBypassed(); }
    bool hasVoiceVst3() const noexcept { return voiceVst3.isLoaded(); }
    juce::String getVoiceVst3Name() const { return voiceVst3.getName(); }
    juce::AudioPluginInstance* getVoiceVst3Processor() const noexcept { return voiceVst3.getProcessor(); }
    EnhancerEngineBridge& getEnhancerBridge() noexcept { return voiceEnhancerBridge; }
    EnhancerEngineBridge& getVoiceEnhancerBridge() noexcept { return voiceEnhancerBridge; }
    EnhancerEngineBridge& getMusicEnhancerBridge() noexcept { return musicEnhancerBridge; }
    askp::ScopeTap& programmeAnalyzerTap() noexcept { return programmeAnalyzer; }
    void setProgrammeAnalyzerEnabled (bool enabled) noexcept
    {
        programmeAnalyzer.setEnabled (enabled);
    }
    void resetProgrammeLoudness() noexcept
    {
        loudnessResetRequested.store (true, std::memory_order_release);
    }
    MonitorOutputClient& getMonitorOutputClient() noexcept { return monitorOutput; }
    askp::LicenseManager& getLicenseManager() noexcept { return voiceEnhancerBridge.licenseManager(); }
    const askp::LicenseManager& getLicenseManager() const noexcept { return voiceEnhancerBridge.licenseManager(); }
    bool fullFeaturesAllowed() const noexcept { return voiceEnhancerBridge.editingAllowed(); }

    juce::StringArray getInputDeviceNames();
    juce::StringArray getOutputDeviceNames();
    juce::StringArray getMonitorOutputDeviceNames();
    juce::StringArray getBroadcastOutputDeviceNames();
    juce::StringArray getPcAudioEndpointNames();
    juce::Array<double> getAvailableSampleRates() const;
    juce::Array<int> getAvailableBufferSizes() const;

    juce::String selectInputDevice (const juce::String& name);
    juce::String selectOutputDevice (const juce::String& name);
    juce::String selectMonitorOutputDevice (const juce::String& name);
    juce::String selectBroadcastOutputDevice (const juce::String& name);
    juce::String selectPcAudioEndpoint (const juce::String& name);
    juce::String getPcAudioEndpointName() const;
    juce::String setSampleRate (double value);
    juce::String setBufferSize (int value);
    void setInputChannelMode (int channels) noexcept { inputChannelMode.store (channels <= 1 ? 1 : 2); }
    int getInputChannelMode() const noexcept { return inputChannelMode.load(); }
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }

    void setInputTrimDb (float value) noexcept;
    float getInputTrimDb() const noexcept { return inputTrimDb.load(); }
    void setSc220FaderDb (float value) noexcept;
    float getSc220FaderDb() const noexcept { return sc220FaderDb.load(); }
    void setSc220Muted (bool value) noexcept { sc220Muted.store (value); }
    bool isSc220Muted() const noexcept { return sc220Muted.load(); }
    void setOutputTrimDb (float value) noexcept;
    float getOutputTrimDb() const noexcept { return outputTrimDb.load(); }
    void setInputTrimBypassed (bool value) noexcept;
    bool isInputTrimBypassed() const noexcept { return inputTrimBypassed.load(); }
    void setOutputTrimBypassed (bool value) noexcept;
    bool isOutputTrimBypassed() const noexcept { return outputTrimBypassed.load(); }

    void setPcAudioEnabled (bool value) noexcept
    {
        pcAudioEnabled.store (value, std::memory_order_release);
        pcLoopback.setCaptureEnabled (value);
    }
    bool isPcAudioEnabled() const noexcept { return pcAudioEnabled.load(); }
    void setPcAudioGainDb (float value) noexcept;
    float getPcAudioGainDb() const noexcept { return pcAudioGainDb.load(); }
    void setPcAudioMuted (bool value) noexcept { pcAudioMuted.store (value); }
    bool isPcAudioMuted() const noexcept { return pcAudioMuted.load(); }
    void setDuckingEnabled (bool value) noexcept { duckingEnabled.store (value); }
    bool isDuckingEnabled() const noexcept { return duckingEnabled.load(); }
    void setDuckingDepthDb (float value) noexcept;
    float getDuckingDepthDb() const noexcept { return duckingDepthDb.load(); }

    // Broadcast gain belongs ONLY to the secondary WASAPI audience renderer.
    // It must never change the native ASIO singer monitoring level.
    void setBroadcastGainDb (float value) noexcept { broadcastOutput.setGainDb (value); }
    float getBroadcastGainDb() const noexcept { return broadcastOutput.getGainDb(); }
    void setMonitorSource (MonitorSource value) noexcept { monitorSource.store (value); }
    MonitorSource getMonitorSource() const noexcept { return monitorSource.load(); }
    void setMonitorGainDb (float value) noexcept { monitorOutput.setGainDb (value); }
    float getMonitorGainDb() const noexcept { return monitorOutput.getGainDb(); }
    void setMonitorMuted (bool value) noexcept { monitorOutput.setMuted (value); }
    bool isMonitorMuted() const noexcept { return monitorOutput.isMuted(); }

    void setEngineEnabled (bool value) noexcept { engineEnabled.store (value); }
    bool isEngineEnabled() const noexcept { return engineEnabled.load(); }
    void setBypassed (bool value) noexcept;
    bool isBypassed() const noexcept { return voiceEnhancerBypassed.load() && musicEnhancerBypassed.load(); }
    void setVoiceEnhancerBypassed (bool value) noexcept;
    bool isVoiceEnhancerBypassed() const noexcept { return voiceEnhancerBypassed.load(); }
    void setMusicEnhancerBypassed (bool value) noexcept;
    bool isMusicEnhancerBypassed() const noexcept { return musicEnhancerBypassed.load(); }
    void setOutputMuted (bool value) noexcept
    {
        // GO LIVE gates only the best-effort broadcast renderer.
        // Never mute/reconfigure native ASIO headphones here.
        outputMuted.store (value, std::memory_order_release);
        broadcastOutput.setMuted (value);
        if (value)
            broadcastOutput.flush(); // Secondary worker clears stale live frames.
    }
    bool isOutputMuted() const noexcept { return outputMuted.load(); }
    void restartAudio();
    bool beginAsioSettings();
    void endAsioSettings();
    void applyVstReferenceConditions() noexcept;

    // Voice Signature Engine (kept under the original API for UI compatibility).
    void setPresetIndex (int index);
    int getPresetIndex() const noexcept;
    juce::StringArray getPresetNames() const;

    void setEnhance (float value) noexcept;
    void setSmartBass (float value) noexcept;
    void setSmartTreble (float value) noexcept;
    void setVocalBody (float value) noexcept;
    void setStereoMagic (float value) noexcept;

    float getEnhance() const noexcept;
    float getSmartBass() const noexcept;
    float getSmartTreble() const noexcept;
    float getVocalBody() const noexcept;
    float getStereoMagic() const noexcept;

    // Independent Music Signature Engine. Music is enhanced before ducking.
    void setMusicPresetIndex (int index);
    int getMusicPresetIndex() const noexcept;
    juce::StringArray getMusicPresetNames() const;
    void setMusicEnhance (float value) noexcept;
    void setMusicSmartBass (float value) noexcept;
    void setMusicSmartTreble (float value) noexcept;
    void setMusicVocalBody (float value) noexcept;
    void setMusicStereoMagic (float value) noexcept;
    float getMusicEnhance() const noexcept;
    float getMusicSmartBass() const noexcept;
    float getMusicSmartTreble() const noexcept;
    float getMusicVocalBody() const noexcept;
    float getMusicStereoMagic() const noexcept;

    MusicalNoiseClean& getNoiseClean() noexcept { return noiseClean; }
    SmoothDownwardExpander& getExpander() noexcept { return expander; }

    Status getStatus() const;
    bool startQualificationTrace();
    void stopQualificationTrace();
    bool isQualificationTraceActive() const noexcept { return qualificationTrace.active(); }
    bool hasQualificationTrace() const noexcept { return qualificationTrace.hasData(); }
    bool saveQualificationTrace (const juce::File& destination);
    void discardQualificationTrace() noexcept { qualificationTrace.discard(); }
    std::unique_ptr<juce::XmlElement> createDeviceState() const;

    void setVisualTapEnabled (bool enabled) noexcept
    {
        voiceEnhancerBridge.setVisualTapEnabled (enabled);
    }

    // AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void audioDeviceError (const juce::String& errorMessage) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void adoptAsioTarget();
    void setAsioTarget (std::unique_ptr<juce::XmlElement> target);
    bool isAsioTargetDevice (juce::AudioIODevice* device) const;
    void clearOutputs (float* const* outputChannelData, int channels, int samples) noexcept;
    void updateMeters (const juce::AudioBuffer<float>& finalOutput,
                       float preLimiterPeakDb) noexcept;
    void refreshDeviceStatus();
    void publishLatencyEstimate() noexcept;
    void collectRetiredFx();
    juce::String applyDeviceSelection (const juce::String* inputName,
                                       const juce::String* outputName);
    void updateInputTrimRouting() noexcept;
    void updateOutputTrimRouting() noexcept;
    static bool looksLikeVirtualCable (const juce::String& name);
    static float peakDb (const juce::AudioBuffer<float>& buffer) noexcept;

    juce::AudioDeviceManager deviceManager;
    // Message-thread-owned recovery policy and desired route.
    AsioRecoveryPolicy asioRecovery;
    std::unique_ptr<juce::XmlElement> asioTarget;
    bool asioSettingsOpen = false, asioRecoveryBusy = false;
    juce::String asioSettingsBeforeXml;
    static_assert (std::atomic<std::uint32_t>::is_always_lock_free);
    std::atomic<std::uint32_t> completedAudioCallbacks { 0 };
    std::atomic<int> asioRecoveryAttempts { 0 };
    std::atomic<bool> asioRecoveryPending { false }, asioCallbackBusy { false };
    std::atomic<bool> asioRouteAllowed { true };
    juce::String expectedAsioDriver; // statusLock; not read in DSP.
    juce::AudioBuffer<float> processBuffer;   // Voice lane, then master mix bus.
    juce::AudioBuffer<float> detectorBuffer;  // Voice detector before fader.
    juce::AudioBuffer<float> pcAudioBuffer;   // Enhanced music, then program ducking.
    juce::AudioBuffer<float> musicCueBuffer;  // Enhanced music fader, pre-ducking.
    juce::MidiBuffer voiceMidi;
    juce::MidiBuffer musicMidi;

    MusicalNoiseClean noiseClean;
    SmoothDownwardExpander expander;
    EnhancerEngineBridge voiceEnhancerBridge;
    EnhancerEngineBridge musicEnhancerBridge;
    LiveVst3Slot voiceVst3; // Voice FX1: retained for generated-UI compatibility.
    std::array<LiveVst3Slot, 2> voiceExtraVst3; // Voice FX2 / FX3.
    std::array<LiveVst3Slot, 3> musicVst3;      // PC Music FX1 / FX2 / FX3.
    LiveVst3Slot& rackAt (int channel, int slot) noexcept;
    const LiveVst3Slot& rackAt (int channel, int slot) const noexcept;
    void rememberFx (int channel, int slot, const juce::File& path, int uid);
    juce::String restoreFx (int channel, int slot, double rate, int block);
    // Message-thread-owned desired records, including unavailable modules.
    std::array<std::unique_ptr<juce::XmlElement>, FxSessionState::slots> fxRecords;
    // Frozen-profile upper-band suppressor: per-engine audio-thread state,
    // never function-static shared across multiple engine instances/devices.
    float p6bLow1L = 0.0f, p6bLow2L = 0.0f;
    float p6bLow1R = 0.0f, p6bLow2R = 0.0f;
    float p6bHighEnvelope = 0.0f, p6bBodyEnvelope = 0.0f;
    float p6bHissGain = 1.0f;
    SmartPleasantPresence pleasantPresence;
    askp::ScopeTap programmeAnalyzer;
    EndpointInterlock endpointInterlock; // Outlives both worker clients.
    PcAudioLoopbackCapture pcLoopback { &endpointInterlock };
    MonitorOutputClient monitorOutput { MonitorOutputClient::EndpointPolicy::physicalOnly, &endpointInterlock };
    MonitorOutputClient broadcastOutput { MonitorOutputClient::EndpointPolicy::virtualCableOnly };
    juce::dsp::Limiter<float> masterLimiter;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGainLinear;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> sc220MixGainLinear;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGainLinear;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> pcGainLinear;

    std::atomic<bool> engineEnabled { true };
    std::atomic<float> inputTrimDb { 0.0f };
    std::atomic<float> sc220FaderDb { 0.0f };
    std::atomic<float> outputTrimDb { 0.0f };
    std::atomic<bool> inputTrimBypassed { false };
    std::atomic<bool> outputTrimBypassed { false };
    std::atomic<int> inputChannelMode { 2 };
    std::atomic<bool> voiceEnhancerBypassed { false };
    std::atomic<bool> musicEnhancerBypassed { false };
    std::atomic<bool> outputMuted { true };
    std::atomic<bool> sc220Muted { false };
    std::atomic<bool> pcAudioEnabled { true };
    std::atomic<float> pcAudioGainDb { -10.0f };
    std::atomic<bool> pcAudioMuted { false };
    std::atomic<bool> pcAudioLoopBlocked { false };
    std::atomic<bool> duckingEnabled { true };
    std::atomic<float> duckingDepthDb { -12.0f };
    std::atomic<float> duckGainDb { 0.0f };
    std::atomic<MonitorSource> monitorSource { MonitorSource::program };
    float duckGainLinear = 1.0f;
    std::array<juce::dsp::IIR::Filter<float>, 2> loudnessShelf;
    std::array<juce::dsp::IIR::Filter<float>, 2> loudnessHighPass;
    ProgrammeLoudnessIntegrator loudnessIntegrator;
    juce::dsp::Oversampling<float> truePeakOversampler {
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false
    };
    float truePeakMaximumLinear = 0.0f;
    std::atomic<float> loudnessLufs { -120.0f };
    std::atomic<float> truePeakDbtp { -120.0f };
    std::atomic<float> loudnessElapsedSeconds { 0.0f };
    std::atomic<bool> loudnessReady { false };
    std::atomic<bool> loudnessResetRequested { false };
    void processProgrammeTelemetry (float* left, float* right, int numSamples, bool reset) noexcept;
    // Declared after its DSP state: transport joins before that state is destroyed.
    ProgrammeTelemetryTransport programmeTelemetry;
    CallbackDeadlineProfile callbackProfile;
    std::atomic<std::uint64_t> qualificationDeviceEpoch { 0 };
    HardwareQualificationTrace qualificationTrace; // message thread only
    void sampleQualificationTrace();

    // ASIO watchdog observes callback lifetime; individual slots own their
    // publication and retirement. There is no mixer-wide plugin swap mute.
    std::atomic<int> audioCallbacksInFlight { 0 };
    std::atomic<bool> callbackRegistered { false };
    std::atomic<bool> running { false };
    std::atomic<bool> deviceOpen { false };
    std::atomic<bool> outputCable { false };
    std::atomic<double> currentSampleRate { 0.0 };
    std::atomic<int> currentBufferSize { 0 };
    std::atomic<float> cpuPercent { 0.0f };
    std::atomic<float> callbackPeakPercent { 0.0f };
    std::atomic<int> callbackDeadlineMisses { 0 };
    std::atomic<float> inputPeakL { -120.0f };
    std::atomic<float> inputPeakR { -120.0f };
    std::atomic<float> outputPeakL { -120.0f };
    std::atomic<float> outputPeakR { -120.0f };
    std::atomic<float> gainReduction { 0.0f };
    std::atomic<float> voiceGainReduction { 0.0f };
    std::atomic<float> musicGainReduction { 0.0f };
    std::atomic<float> masterGainReduction { 0.0f };
    std::atomic<int> dropoutCount { 0 };
    std::atomic<int> totalLatencySamples { 0 };
    std::atomic<int> voiceLatencySamples { 0 };
    std::atomic<int> musicDspLatencySamples { 0 };

    mutable juce::CriticalSection statusLock;
    juce::String currentInputName;
    juce::String currentOutputName;
    juce::String pcAudioRoutingError;
    juce::String lastError;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveAudioEngine)
};

} // namespace askp::live

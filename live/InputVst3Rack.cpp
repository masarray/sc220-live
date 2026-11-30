#include "InputVst3Rack.h"
#include <cmath>

namespace askp::live {

juce::String InputVst3Rack::createPrepared (const juce::File& file, double sampleRate,
                                           int blockSize, PreparedInstance& result, const int* expectedUid)
{
    result.reset();
    if (! file.exists() || ! file.hasFileExtension (".vst3"))
        return "Select an installed .vst3 module or bundle.";
    if (sampleRate <= 0.0 || blockSize <= 0)
        return "Open an audio device before loading a VST3 effect.";

    // Deliberately scan only the user-selected bundle; no startup plugin scan.
    juce::VST3PluginFormat scanner;
    juce::OwnedArray<juce::PluginDescription> descriptions;
    scanner.findAllTypesForFile (descriptions, file.getFullPathName());
    if (descriptions.isEmpty())
        return "No compatible VST3 audio effect found in the selected path.";

    juce::AudioPluginFormatManager formats;
    formats.addFormat (new juce::VST3PluginFormat());
    juce::String error;
    PreparedInstance candidate;
    for (auto* desc : descriptions)
    {
        if (desc == nullptr || desc->isInstrument
            || (expectedUid != nullptr && desc->uniqueId != *expectedUid))
            continue;
        candidate = formats.createPluginInstance (*desc, sampleRate, blockSize, error);
        if (candidate != nullptr)
            break;
    }
    if (candidate == nullptr)
        return error.isNotEmpty() ? error : "No compatible audio effect could be created.";

    // Preserve each plugin's bus topology. A professional dynamics plugin
    // such as ArSonComp may advertise an OPTIONAL sidechain input bus: JUCE
    // rejects a freshly constructed one-input-bus layout even though the main
    // signal path is stereo. Explicitly disable every auxiliary bus, while
    // retaining its existence and enforcing exactly 2 active IN/OUT channels.
    auto layout = candidate->getBusesLayout();
    if (layout.inputBuses.isEmpty() || layout.outputBuses.isEmpty())
        return "A stereo audio effect requires main input and output buses.";
    layout.inputBuses.set (0, juce::AudioChannelSet::stereo());
    layout.outputBuses.set (0, juce::AudioChannelSet::stereo());
    for (int bus = 1; bus < layout.inputBuses.size(); ++bus)
        layout.inputBuses.set (bus, juce::AudioChannelSet::disabled());
    for (int bus = 1; bus < layout.outputBuses.size(); ++bus)
        layout.outputBuses.set (bus, juce::AudioChannelSet::disabled());

    if (! candidate->setBusesLayout (layout)
        || candidate->getTotalNumInputChannels() != 2
        || candidate->getTotalNumOutputChannels() != 2)
        return "VST3 must expose exactly 2 active stereo main IN/OUT channels; "
               "optional sidechain buses are disabled for SC220 Live.";

    // Initialisation is strictly outside the realtime callback, following
    // Steinberg's VST3 main-thread lifecycle contract.
    candidate->setRateAndBufferSizeDetails (sampleRate, blockSize);
    candidate->prepareToPlay (sampleRate, blockSize);
    candidate->reset();
    if (! validLatency (candidate->getLatencySamples()))
    {
        candidate->releaseResources();
        return "Plugin latency exceeds the live voice rack's supported alignment (8192 samples).";
    }
    result = std::move (candidate);
    return {};
}

void InputVst3Rack::allocateDryAlignment (double sampleRate, int maximumBlockSize)
{
    const int capacity = juce::jmax (1, maximumBlockSize);
    const int initialLatency = instance != nullptr ? instance->getLatencySamples() : 0;
    reportedLatency.store (initialLatency, std::memory_order_relaxed);
    dryDelaySamples = validLatency (initialLatency) ? initialLatency : 0;
    effectiveLatency.store (dryDelaySamples, std::memory_order_relaxed);
    latencyRejected.store (! validLatency (initialLatency), std::memory_order_relaxed);
    originalDry.setSize (2, capacity, false, true, false);
    // Reserve capacity on the control thread, never change it in process().
    delayAlignedDry.setSize (2, maximumAcceptedPluginLatency + 1, false, true, false);
    delayAlignedDry.clear();
    dryDelayPosition = 0;
    wetWarmupRemaining = 0;
    bypassMix.reset (sampleRate, 0.012);
    bypassMix.setCurrentAndTargetValue (isBypassed() || ! validLatency (initialLatency) ? 1.0f : 0.0f);
    if (instance != nullptr)
    {
        instance->addListener (this);
        listening = true;
    }
}

void InputVst3Rack::audioProcessorChanged (juce::AudioProcessor* processor,
                                          const ChangeDetails& details)
{
    // JUCE setLatencySamples notifies synchronously. Read its plain integer
    // on the notifying thread, then transfer it to DSP through our atomic.
    // Do not allocate, lock, reconfigure the plugin or post a GUI event here.
    if (details.latencyChanged)
        reportedLatency.store (processor->getLatencySamples(), std::memory_order_release);
}

void InputVst3Rack::appendZeroLatencyHistory (int samples) noexcept
{
    // Maintain past input for a later reported latency change. In the common
    // zero-latency case use at most two contiguous copies per channel/block
    // (more only for unusually large blocks), not per-frame ring indexing.
    const int capacity = delayAlignedDry.getNumSamples();
    int offset = 0;
    while (offset < samples)
    {
        const int n = juce::jmin (samples - offset, capacity - dryDelayPosition);
        for (int ch = 0; ch < 2; ++ch)
            delayAlignedDry.copyFrom (ch, dryDelayPosition, originalDry, ch, offset, n);
        dryDelayPosition += n;
        if (dryDelayPosition == capacity) dryDelayPosition = 0;
        offset += n;
    }
}

void InputVst3Rack::install (PreparedInstance replacement,
                             double sampleRate, int maximumBlockSize, bool initiallyBypassed)
{
    release();
    instance = std::move (replacement);
    name = instance != nullptr ? instance->getName() : juce::String();
    bypassed.store (initiallyBypassed, std::memory_order_release);
    prepared = instance != nullptr;
    if (prepared)
        allocateDryAlignment (sampleRate, maximumBlockSize);
}

void InputVst3Rack::clear()
{
    release();
    instance.reset();
    name.clear();
    originalDry.setSize (0, 0);
    delayAlignedDry.setSize (0, 0);
    dryDelayPosition = dryDelaySamples = 0;
}

void InputVst3Rack::prepare (double sampleRate, int maximumBlockSize)
{
    if (instance == nullptr) return;
    release();
    instance->setRateAndBufferSizeDetails (sampleRate, maximumBlockSize);
    instance->prepareToPlay (sampleRate, maximumBlockSize);
    instance->reset();
    allocateDryAlignment (sampleRate, maximumBlockSize);
    prepared = true;
}

void InputVst3Rack::release()
{
    if (instance != nullptr && listening)
    {
        instance->removeListener (this);
        listening = false;
    }
    if (instance != nullptr && prepared)
        instance->releaseResources();
    prepared = false;
    effectiveLatency.store (0, std::memory_order_relaxed);
    latencyRejected.store (false, std::memory_order_relaxed);
}

void InputVst3Rack::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) noexcept
{
    if (! prepared || instance == nullptr)
        return;
    const int samples = buffer.getNumSamples();
    if (samples <= 0 || samples > originalDry.getNumSamples() || buffer.getNumChannels() != 2)
        return; // Never allocate in the callback, even after a driver block-size change.

    for (int channel = 0; channel < 2; ++channel)
        originalDry.copyFrom (channel, 0, buffer, channel, 0, samples);

    const int before = reportedLatency.load (std::memory_order_acquire);
    midi.clear();
    if (validLatency (before))
        instance->processBlock (buffer, midi);
    const int after = reportedLatency.load (std::memory_order_acquire);
    const bool rejected = ! validLatency (after);
    const int nextDelay = rejected ? 0 : after;
    const bool wasRejected = latencyRejected.load (std::memory_order_relaxed);
    if (wasRejected != rejected)
        latencyRejected.store (rejected, std::memory_order_relaxed);
    // A changed delay invalidates the wet timeline. Keep aligned dry until
    // at least the newly reported delay has been processed, then use the
    // existing wet ramp. No extra latency or buffering is added to the path.
    // Vendor-specific state/tails or a native restart may still be discontinuous.
    if (before != after || nextDelay != dryDelaySamples || wasRejected != rejected)
    {
        dryDelaySamples = nextDelay;
        effectiveLatency.store (nextDelay, std::memory_order_relaxed);
        wetWarmupRemaining = rejected ? 0 : nextDelay;
        bypassMix.setCurrentAndTargetValue (1.0f);
    }
    else if (rejected || wetWarmupRemaining > 0)
    {
        wetWarmupRemaining = juce::jmax (0, wetWarmupRemaining - samples);
        bypassMix.setCurrentAndTargetValue (1.0f);
    }
    else
        bypassMix.setTargetValue (isBypassed() ? 1.0f : 0.0f);

    if (dryDelaySamples == 0)
    {
        appendZeroLatencyHistory (samples);
        if (! bypassMix.isSmoothing())
        {
            const bool dry = bypassMix.getCurrentValue() >= 1.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* dst = buffer.getWritePointer (ch);
                const auto* src = originalDry.getReadPointer (ch);
                for (int i = 0; i < samples; ++i)
                    if (dry || ! std::isfinite (dst[i]))
                        dst[i] = std::isfinite (src[i]) ? src[i] : 0.0f;
            }
            return;
        }
    }

    // Warm bypass preserves plugin state and tail. Zero-latency history
    // was already copied above; nonzero alignment reads the bounded ring.
    const int ringSize = delayAlignedDry.getNumSamples();
    const auto* dryL = originalDry.getReadPointer (0);
    const auto* dryR = originalDry.getReadPointer (1);
    auto* wetL = buffer.getWritePointer (0);
    auto* wetR = buffer.getWritePointer (1);
    auto* ringL = delayAlignedDry.getWritePointer (0);
    auto* ringR = delayAlignedDry.getWritePointer (1);
    const auto finiteDry = [] (float value) noexcept
    {
        return std::isfinite (value) ? value : 0.0f;
    };
    const auto blend = [] (float wet, float dry, float weight) noexcept
    {
        if (! std::isfinite (wet) || weight >= 1.0f)
            return dry;
        if (weight <= 0.0f)
            return wet;
        return wet * (1.0f - weight) + dry * weight;
    };
    for (int i = 0; i < samples; ++i)
    {
        const float weight = bypassMix.getNextValue();
        float left = finiteDry (dryL[i]);
        float right = finiteDry (dryR[i]);
        if (dryDelaySamples != 0)
        {
            int readPosition = dryDelayPosition - dryDelaySamples;
            if (readPosition < 0)
                readPosition += ringSize;
            ringL[dryDelayPosition] = left;
            ringR[dryDelayPosition] = right;
            left = finiteDry (ringL[readPosition]);
            right = finiteDry (ringR[readPosition]);
            if (++dryDelayPosition == ringSize)
                dryDelayPosition = 0;
        }
        wetL[i] = blend (wetL[i], left, weight);
        wetR[i] = blend (wetR[i], right, weight);
    }
}
} // namespace askp::live

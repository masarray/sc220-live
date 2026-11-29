#include "InputVst3Rack.h"
#include "LiveVst3Slot.h"
#include "FxSessionState.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    if (argc == 3 && juce::String (argv[1]) == "--generic")
    {
        const auto plugin = juce::File (juce::String::fromUTF8 (argv[2]));
        askp::live::InputVst3Rack::PreparedInstance effect;
        const auto error = askp::live::InputVst3Rack::createPrepared (
            plugin, 48000.0, 256, effect);
        if (error.isNotEmpty())
        {
            std::cerr << "Generic VST3 instantiation failed: " << error << "\n";
            return 3;
        }
        // Real vendor state roundtrip through the production session codec.
        juce::MemoryBlock raw, decoded;
        effect->getStateInformation (raw);
        if (raw.getSize() > askp::live::FxSessionState::maxStateBytes) return 12;
        const int uid = effect->getPluginDescription().uniqueId;
        auto record = askp::live::FxSessionState::emptyRecord (0);
        record->setAttribute ("state", raw.getSize() == 0 ? juce::String()
            : juce::Base64::toBase64 (raw.getData(), raw.getSize()));
        if (! askp::live::FxSessionState::decode (*record, decoded) || raw != decoded) return 13;
        askp::live::InputVst3Rack::PreparedInstance restored;
        if (askp::live::InputVst3Rack::createPrepared (plugin, 48000.0, 256, restored, &uid).isNotEmpty()
            || restored->getPluginDescription().uniqueId != uid) return 14;
        if (decoded.getSize() != 0)
            restored->setStateInformation (decoded.getData(), static_cast<int> (decoded.getSize()));
        effect->releaseResources();
        effect.reset();
        askp::live::InputVst3Rack rack;
        rack.install (std::move (restored), 48000.0, 256);
        std::cout << "PASS: vendor state encoded/decoded and restored to exact VST3 UID\\n";
        if (rack.getLatencySamples() > 8192)
            return 4;
        juce::MidiBuffer midi;
        const int latency = rack.getLatencySamples();
        const auto inputAt = [] (int channel, int frame)
        {
            if (frame < 0) return 0.0f;
            return static_cast<float> ((frame * (channel == 0 ? 17 : 29) + channel * 13) % 101 - 50) * 0.001f;
        };
        int frame = 0;
        int checked = 0;
        for (int i = 0; i < 160; ++i)
        {
            const int size = i % 3 == 0 ? 64 : (i % 3 == 1 ? 128 : 256);
            juce::AudioBuffer<float> block (2, size);
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < size; ++s)
                    block.setSample (ch, s, inputAt (ch, frame + s));
            const bool bypass = frame >= 4096;
            rack.setBypassed (bypass);
            rack.process (block, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < size; ++s)
                {
                    const float actual = block.getSample (ch, s);
                    if (! std::isfinite (actual))
                        return 5;
                    // 12 ms bypass ramp at 48 kHz, plus a conservative block.
                    // Test the entire aligned dry stream, not just finiteness.
                    if (frame + s >= 5500)
                    {
                        const float expected = inputAt (ch, frame + s - latency);
                        if (std::abs (actual - expected) > 1.0e-6f)
                        {
                            std::cerr << "Latency-aligned bypass mismatch at " << frame + s << "\n";
                            return 6;
                        }
                        ++checked;
                    }
                }
            frame += size;
        }
        if (checked == 0) return 7;
        std::cout << "PASS: variable-block stereo host, latency-aligned bypass (" << checked
                  << " samples), latency=" << latency << "\n";
        // Actual production slot: repeatedly publish prepared sibling instances
        // while the same audio signal continues, then remove to dry.
        askp::live::LiveVst3Slot liveSlot;
        liveSlot.prepare (48000.0, 256);
        juce::AudioBuffer<float> liveBlock (2, 256);
        for (int replacement = 0; replacement < 3; ++replacement)
        {
            askp::live::InputVst3Rack::PreparedInstance next;
            if (askp::live::InputVst3Rack::createPrepared (plugin, 48000.0, 256, next).isNotEmpty()
                || ! liveSlot.install (std::move (next), 48000.0, 256))
                return 8;
            for (int b = 0; b < 8; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int s = 0; s < 256; ++s)
                        liveBlock.setSample (ch, s, inputAt (ch, b * 256 + s));
                liveSlot.process (liveBlock, midi);
                for (int ch = 0; ch < 2; ++ch)
                    for (int s = 0; s < 256; ++s)
                        if (! std::isfinite (liveBlock.getSample (ch, s))) return 9;
            }
        }
        if (! liveSlot.clear()) return 10;
        for (int b = 0; b < 3; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < 256; ++s)
                    liveBlock.setSample (ch, s, inputAt (ch, b * 256 + s));
            liveSlot.process (liveBlock, midi);
            if (b > 0)
                for (int ch = 0; ch < 2; ++ch)
                    for (int s = 0; s < 256; ++s)
                        if (std::abs (liveBlock.getSample (ch, s) - inputAt (ch, b * 256 + s)) > 1.0e-6f)
                            return 11;
        }
        std::cout << "PASS: actual live slot replacement and dry removal\n";
        return 0;
    }
    if (argc != 2) { std::cerr << "Usage: smoke [--generic] <bundled .vst3 path>\n"; return 2; }
    const auto bundle = juce::File (juce::String::fromUTF8 (argv[1]));
    if (! bundle.exists() || ! bundle.hasFileExtension (".vst3"))
        { std::cerr << "Bundled VST3 not found\n"; return 2; }

    constexpr int blockSize = 256;
    constexpr double rate = 48000.0;
    askp::live::InputVst3Rack voices[2];
    const char* required[] = { "Factory Preset", "Enhance", "Smart Bass",
                               "Smart Treble", "Vocal Body", "Stereo Magic", "Bypass" };
    for (int lane = 0; lane < 2; ++lane)
    {
        askp::live::InputVst3Rack::PreparedInstance prepared;
        auto error = askp::live::InputVst3Rack::createPrepared (bundle, rate, blockSize, prepared);
        if (error.isNotEmpty()) { std::cerr << "VST instantiate failed: " << error << "\n"; return 3; }
        for (const auto* requiredName : required)
        {
            bool found = false;
            for (auto* param : prepared->getParameters())
                if (param && param->getName (128).equalsIgnoreCase (requiredName))
                    found = true;
            if (! found) { std::cerr << "Missing VST parameter: " << requiredName << "\n"; return 4; }
        }
        voices[lane].install (std::move (prepared), rate, blockSize);
    }

    juce::AudioBuffer<float> samples (2, blockSize);
    juce::MidiBuffer midi;
    for (int block = 0; block < 32; ++block)
    {
        for (int channel = 0; channel < 2; ++channel)
        {
            samples.clear (channel, 0, blockSize);
            if (block == 0) samples.setSample (channel, 0, 0.125f);
        }
        midi.clear();
        voices[block % 2].setBypassed (block >= 16);
        voices[block % 2].process (samples, midi);
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = 0; sample < blockSize; ++sample)
                if (! std::isfinite (samples.getSample (channel, sample)))
                    { std::cerr << "Nonfinite output in VST processing\n"; return 5; }
    }
    std::cout << "PASS: two official VST3 instances loaded, all required parameters present, output finite\n";
    return 0;
}

#include "InputVst3Rack.h"
#include "LiveVst3Slot.h"
#include "FxSessionState.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <cstring>
#include <iostream>
#include <array>

namespace {
// Deterministic hosted processor, not a commercial VST3 or hardware test.
// Exercise the actual InputVst3Rack, including JUCE latency notification,
// dry history across block changes, bypass and bounded rejection.
class LatencyFixture final : public juce::AudioPluginInstance
{
public:
    LatencyFixture() : AudioPluginInstance (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}
    const juce::String getName() const override { return "LatencyFixture"; }
    void fillInPluginDescription (juce::PluginDescription& d) const override { d.name = getName(); }
    void prepareToPlay (double, int) override { reset(); }
    void releaseResources() override {}
    void reset() override { position = 0; history = {}; }
    void changeLatency (int n) { delay = n; setLatencySamples (n); }
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        ++calls;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float in = buffer.getSample (ch, i);
                auto& ring = history[static_cast<std::size_t> (ch)];
                ring[static_cast<std::size_t> (position)] = in;
                const int read = (position + capacity - juce::jlimit (0, capacity - 1, delay)) % capacity;
                buffer.setSample (ch, i, 2.0f * ring[static_cast<std::size_t> (read)]);
            }
            if (++position == capacity) position = 0;
        }
    }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
    int calls = 0;
private:
    static constexpr int capacity = 8193;
    std::array<std::array<float, capacity>, 2> history {};
    int position = 0, delay = 0;
};

bool latencyAudit()
{
    using Rack = askp::live::InputVst3Rack;
    auto plugin = std::make_unique<LatencyFixture>();
    auto* fixture = plugin.get();
    fixture->changeLatency (37);
    fixture->prepareToPlay (48000.0, 256);
    Rack rack;
    rack.install (std::move (plugin), 48000.0, 256, true);
    juce::MidiBuffer midi;
    int frame = 0, blockIndex = 0;
    const auto input = [] (int ch, int n)
    {
        return n < 0 ? 0.0f : static_cast<float> (0.2 * std::sin (n * 0.017 + ch * 0.9));
    };
    const auto run = [&] (int delay, int blocks, bool wet, int ignore)
    {
        const int start = frame;
        constexpr int sizes[] { 1, 17, 64, 128, 256 };
        for (int k = 0; k < blocks; ++k)
        {
            const int n = sizes[blockIndex++ % 5];
            juce::AudioBuffer<float> audio (2, n);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    audio.setSample (ch, i, input (ch, frame + i));
            rack.process (audio, midi);
            if (rack.getLatencySamples() != delay) return false;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                {
                    const float actual = audio.getSample (ch, i);
                    if (! std::isfinite (actual)
                        || (frame + i - start >= ignore
                            && std::abs (actual - (wet ? 2.0f : 1.0f)
                                                 * input (ch, frame + i - delay)) > 1.0e-6f))
                        return false;
                }
            frame += n;
        }
        return true;
    };
    if (! run (37, 100, false, 0)) return false;
    fixture->changeLatency (0);
    if (! run (0, 50, false, 0)) return false;
    fixture->changeLatency (8192);
    if (! run (8192, 100, false, 0)) return false; // Uses zero-latency history.
    fixture->changeLatency (8193);
    const int before = fixture->calls;
    if (! run (0, 10, false, 0) || fixture->calls != before
        || ! rack.getName().contains ("[LATENCY]")) return false;
    fixture->changeLatency (73);
    if (! run (73, 20, false, 0) || fixture->calls <= before
        || rack.getName().contains ("[LATENCY]")) return false;
    rack.setBypassed (false);
    if (! run (73, 50, true, 1000)) return false;
    // Active recovery from a rejected latency must not replay stale wet audio.
    fixture->changeLatency (8193);
    const int activeCalls = fixture->calls;
    if (! run (0, 10, false, 0) || fixture->calls != activeCalls) return false;
    fixture->changeLatency (8192);
    if (! run (8192, 30, false, 0)) return false; // Less than one delay of fresh input.
    if (! run (8192, 150, true, 9500)) return false;
    fixture->changeLatency (73);
    if (! run (73, 50, true, 1000)) return false;
    rack.setBypassed (true);
    return run (73, 50, false, 1000);
}

bool sessionCodecAudit()
{
    using State = askp::live::FxSessionState;
    juce::XmlElement root ("SC220FxRack");
    root.setAttribute ("version", 1);
    for (int i = 0; i < State::slots; ++i)
        root.addChildElement (State::emptyRecord (i).release());
    if (! State::valid (&root) || State::valid (nullptr)) return false;
    auto* node = root.getFirstChildElement();
    node->setAttribute ("kind", "bundle");
    node->setAttribute ("path", "ArSonEQ");
    node->setAttribute ("uid", -731);
    node->setAttribute ("bypass", true);
    const unsigned char bytes[] { 0, 1, 127, 128, 255 };
    node->setAttribute ("state", juce::Base64::toBase64 (bytes, sizeof bytes));
    auto parsed = juce::XmlDocument::parse (root.toString());
    juce::MemoryBlock decoded;
    if (! State::valid (parsed.get())) return false;
    const auto* saved = State::find (*parsed, 0);
    if (! saved || ! saved->getBoolAttribute ("bypass")
        || ! State::decode (*saved, decoded)
        || decoded.getSize() != sizeof bytes
        || std::memcmp (decoded.getData(), bytes, sizeof bytes) != 0) return false;
    if (State::find (*parsed, 5)->getStringAttribute ("kind") != "empty") return false;
    node->setAttribute ("state", "!!!");
    if (State::decode (*node, decoded)) return false;
    node->setAttribute ("state", "");
    node->setAttribute ("path", "../untrusted");
    if (State::valid (&root)) return false;
    node->setAttribute ("path", "ArSonEQ");
    root.setAttribute ("version", 99);
    if (State::valid (&root)) return false;
    root.setAttribute ("version", 1);
    root.addChildElement (State::emptyRecord (0).release());
    if (State::valid (&root)) return false;
    juce::XmlElement pending ("SC220FxRack");
    pending.setAttribute ("version", State::version);
    for (int i = 0; i < State::slots; ++i)
        pending.addChildElement ((i < 3 ? State::factoryRecord (i) : State::emptyRecord (i)).release());
    auto roundtrip = juce::XmlDocument::parse (pending.toString());
    if (! State::valid (roundtrip.get()) || State::factoryRecord (3)) return false;
    if (State::find (*roundtrip, 0)->getStringAttribute ("kind") != "factory"
        || State::find (*roundtrip, 5)->getStringAttribute ("kind") != "empty") return false;
    pending.setAttribute ("version", 1);
    if (State::valid (&pending)) return false;
    pending.setAttribute ("version", State::version);
    pending.getFirstChildElement()->setAttribute ("path", "ArSonVerb");
    if (State::valid (&pending)) return false;
    pending.getFirstChildElement()->setAttribute ("path", "ArSonEQ");
    pending.getFirstChildElement()->setAttribute ("uid", 0);
    return ! State::valid (&pending);
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    if (! latencyAudit()) { std::cerr << "Latency alignment regression failed\n"; return 18; }
    std::cout << "PASS: production rack nonzero/dynamic latency, bounded invalid-latency dry recovery and warm bypass\n";
    if (! sessionCodecAudit()) { std::cerr << "Session codec regression failed\\n"; return 15; }
    std::cout << "PASS: six-slot session schema, pending factory identity, explicit empty, binary state and invalid record rejection\\n";
    if (argc == 2 && juce::String (argv[1]) == "--fixture-only")
    {
        askp::live::InputVst3Rack empty;
        juce::AudioBuffer<float> audio (2, 64);
        juce::MidiBuffer midi;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < audio.getNumSamples(); ++i)
                audio.setSample (ch, i, 0.001f * static_cast<float> (i + ch));
        empty.process (audio, midi);
        if (empty.getLatencySamples() != 0) return 19;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < audio.getNumSamples(); ++i)
                if (audio.getSample (ch, i) != 0.001f * static_cast<float> (i + ch))
                    return 20;
        std::cout << "PASS: absent external plugin preserves dry signal and zero latency\n";
        return 0;
    }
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
        const int wrongUid = uid == 0 ? 1 : 0;
        askp::live::InputVst3Rack::PreparedInstance wrong;
        if (askp::live::InputVst3Rack::createPrepared (plugin, 48000.0, 256, wrong, &wrongUid).isEmpty()
            || wrong != nullptr) return 16;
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
        rack.install (std::move (restored), 48000.0, 256, true);
        if (! rack.isBypassed()) return 17;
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

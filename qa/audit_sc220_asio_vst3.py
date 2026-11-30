#!/usr/bin/env python3
"""Public SC220 source-only CI gates: no private DSP checkout or local runner."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
def source(name): return (root/name).read_text(encoding="utf-8")
def require(v,msg):
    if not v: raise AssertionError(msg)

cmake=source("CMakeLists.txt")
bridge=source("live/EnhancerEngineBridge.cpp")
header=source("live/EnhancerEngineBridge.h")
engine=source("live/LiveAudioEngine.cpp")
monitor=source("live/MonitorOutputClient.cpp")
rack=source("live/InputVst3Rack.cpp")
noise=source("live/MusicalNoiseClean.cpp")
require("JUCE_ASIO=1" in cmake and "JUCE_PLUGINHOST_VST3=1" in cmake,
        "Windows ASIO/VST3 host support missing")
require("askp-vst" not in cmake and "ASKP_DSP_SOURCE" not in cmake,
        "Build must not require the proprietary ASK-P checkout")
require("LicenseManager.cpp" in cmake and "EnhancerEngineBridge.cpp" in cmake,
        "SC220 license and plugin facade must build from this repository")
require('#include "PluginProcessor.h"' not in header,
        "Private ASK-P processor header is forbidden in the runtime")
require("loadBundled" in bridge and "getParameters()" in bridge,
        "Voice and Music must load first-party binary plugin via parameter facade")
require("voiceEnhancerBridge.loadBundled" in engine
        and "musicEnhancerBridge.loadBundled" in engine,
        "First-party VST3 must be loaded independently for both audio lanes")
require("LiveVst3Slot voiceVst3" in source("live/LiveAudioEngine.h")
        and "vstSwapSuspended" not in engine,
        "P20 must publish each slot without suspending the entire mixer")
push=monitor.split("void MonitorOutputClient::push (",1)[1].split(
    "MonitorOutputClient::Status MonitorOutputClient::getStatus()",1)[0]
require("enqueueFromAudioThread" in push and "AcquireSRWLock" not in push,
        "Monitor callback may only publish SPSC data")
require("void run() override" in monitor and "renderAvailableLocked" in monitor,
        "Physical monitor must render on its own worker")
require("buffer.setSample" not in noise.split("void MusicalNoiseClean::process (",1)[1].split(
    "void SmoothDownwardExpander::prepare",1)[0], "Noise Learn must not delay dry voice")
ui=source("live/SC220MainComponent.cpp")
application=source("live/LiveApplication.cpp")
p14=source("cmake/SC220P14AsioFirstBroadcast.cmake")
require("selectOutputDevice (name);" not in engine,
        "Legacy auto VB-CABLE output switch must not steal ASIO at startup")
require("setBroadcastGainDb (static_cast<float> (streamFader.getValue()))" in ui,
        "STREAM fader must exclusively control the WASAPI broadcast gain")
require("file->getDoubleValue (\"broadcastGainDb\", legacyStreamGain)" in application,
        "Restore broadcast gain independently and migrate old streaming fader")
require("broadcastOutput.push (voiceBlock, numSamples)" in p14
        and "juce::FloatVectorOperations::copy (outputChannelData[channel]" in p14,
        "Post-FX broadcast must follow native ASIO output with no second device")
require('getBundledFxFile (const juce::String& pluginName)' in engine,
        "SC220 VST3 internal catalogue must be explicit, not arbitrary folder scanning")
session=source("live/FxSessionState.h")
require(all(f'case {index}: return "{name}";' in session for index, name in enumerate(("ArSonEQ", "ArSonComp", "ArSonVerb")))
        and "FxSessionState::factoryRecord (slot)" in engine,
        "SC220 Voice startup must retain pinned EQ/Comp/Verb insert order and unavailable identities")
require('BUNDLED  /  SC220 INTERNAL FX' in source('cmake/SC220P11DigitalMixerFxWorkflow.cmake'),
        "All six FX slots must expose one-click internal sibling plugin choices")
require('stage_sc220_sibling_vst3.py' in source('.github/workflows/sc220-public-windows-ci.yml'),
        "Windows packaging must verify sibling SHA256 and install VST3 bundles")
require("getTotalNumOutputChannels() != 2" in rack,
        "Require a stereo VST3 output bus")
for f in list((root/".github/workflows").glob("*.yml")):
    require(not re.search("self-hosted",source(str(f.relative_to(root))),re.I),
            "Public CI must not use local runner")
print("PASS: PUBLIC SC220 VST3 host, source independence, ASIO, SPSC realtime policies")

# P17: control mailbox and the two-atomic quiescence handshake.
monitor = source("live/MonitorOutputClient.cpp")
selection = monitor.split("MonitorOutputClient::selectOutputDevice (", 1)[1].split("MonitorOutputClient::push (", 1)[0]
require("playbackLock" not in selection and "selectionLock" in selection,
        "UI endpoint selection must not wait for WASAPI driver/render lock")
require("inFlight.fetch_add (1, std::memory_order_seq_cst)" in engine,
        "ASIO watchdog callback lifetime must remain tracked")
slot = source("live/LiveVst3Slot.h")
publication = source("live/RealtimeSlotPublication.h")
require("publication.publish (current.get())" in slot
        and "publication.drained()" in slot and "retired.reset()" in slot
        and "std::memory_order_seq_cst" in publication,
        "P20 publication must defer old processor reclamation")
slot_process = slot.split("    void process (", 1)[1].split("private:", 1)[0]
require("ScopedLock" not in slot_process and "Lease lease" in slot_process,
        "P20 slot processing must not take a control lock")

# P18 capture safety: backing storage and FIFO reset require a closed/drained read gate.
pc = source("live/PcAudioLoopbackCapture.cpp")
require("RealtimeReadGate::Lease lease (readGate)" in pc and "while (! readGate.drained())" in pc,
        "PC Audio callback must use lifecycle-safe capture admission")
require("captureOnce();" in pc and "wait (1000)" in pc and "isUnsafeVirtualEndpoint (endpointName)" in pc,
        "PC capture retries and rejects resolved virtual endpoints independently")
require("outputFrames, pending, 0" in pc and "pending -= usedL" in pc,
        "PC packet SRC must use bounded input and carry unconsumed samples")
require("Thread::Priority::highest" not in pc,
        "Secondary PC loopback must not use highest thread priority")

# P18 hardening: active endpoint changes must not stop the capture thread or
# resize the FIFO from a GUI routing operation.
selector = source("cmake/FinalizeSC220NaturalLivePath.cmake").split("set(_pc_select_replacement", 1)[1].split("sc220_natural_replace_range", 1)[0]
require("pcLoopback.selectEndpoint (requested)" in selector
        and "pcLoopback.stop()" not in selector
        and "pcLoopback.prepare (" not in selector
        and "pcLoopback.start()" not in selector,
        "PC endpoint selection must be worker-owned and preserve FIFO/ASIO lifetime")
require("endpointGeneration.advance()" in pc and "while (! superseded())" in pc
        and "if (superseded())" in pc,
        "PC capture worker must retire superseded sessions and packets")

# P18.2: current default follows identity on the worker; the capture epoch
# prevents old sessions from supplying audio after selection changes.
require("endpointGeneration.matches (generation)" in pc
        and "endpointGeneration.publish (generation)" in pc
        and "nextDefaultCheck = now + 500.0" in pc
        and "getDeviceId (*currentDefault.Get()) != resolvedId" in pc,
        "Capture must follow actual default identity and gate stale session data")
require("pcLoopback.prepare (sampleRate, 1200, primaryPlayback)" in source("cmake/SC220P3RoutingCore.cmake")
        and "endpointNamesMatch (endpointName, excludedPrimaryPlayback)" in pc,
        "Startup must retain recovery worker and validate primary output exclusion at open")

require("captureEnabled.exchange" in pc and "if (! captureEnabled.load" in pc,
        "OFF must park the worker without stopping the ASIO graph")

# P21: correction lives in secondary workers; do not add conversion to ASIO.
require("AdaptiveClockController driftController" in pc and "baseRatio * (1.0 + correction * 1.0e-6)" in pc and "capturePrimed" in pc,
        "P21 capture must correct independent clocks even at equal nominal rate")
require("AdaptiveClockController driftController" in monitor and "framesToWrite, staged, 0" in monitor,
        "P21 render must use bounded adaptive interpolation")

require("totalQueued = ready + juce::roundToInt (padding * baseRatio)" in monitor
        and "paddingLimit > padding ? paddingLimit - padding : 0" in monitor
        and "primed.exchange (false" in monitor,
        "P21 render controls combined software/endpoint occupancy and re-primes once per starvation")
require("consumerBlockFrames.store (numSamples" in pc and "consumerBlockFrames.load" in pc,
        "P21 capture controller must follow the actual consumer block target")

# P25 actual endpoint admission must remain worker-only.
require("EndpointInterlock endpointInterlock" in source("live/LiveAudioEngine.h")
        and "EndpointInterlock::Role::capture" in pc and "EndpointInterlock::Role::aux" in monitor,
        "Capture and AUX must share resolve-time endpoint admission")
require("endpointLease" not in push and "endpointInterlock" not in push,
        "ASIO publication must not access the endpoint interlock")

# Latency requests are transferred by listener; never query JUCE's plain int in DSP.
rack_process = rack.split("void InputVst3Rack::process (", 1)[1]
require("reportedLatency.load" in rack_process and "getLatencySamples()" not in rack_process
        and "setSize (" not in rack_process and "addListener" not in rack_process,
        "P25 latency alignment must use bounded preallocated history and atomic notification")

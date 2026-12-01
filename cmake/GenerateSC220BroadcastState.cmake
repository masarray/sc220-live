# Generate the application source with persisted Monitor Bus and Music Signature
# state. The original application remains the reviewed source authority.

if(NOT DEFINED SC220_APP_SOURCE OR NOT DEFINED SC220_APP_GENERATED_SOURCE)
    message(FATAL_ERROR "SC220 broadcast-state generator requires source and destination")
endif()

file(READ "${SC220_APP_SOURCE}" _app)

function(sc220_state_replace_once variable_name label anchor replacement)
    set(_value "${${variable_name}}")
    string(FIND "${_value}" "${anchor}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "SC220 broadcast-state anchor changed: ${label}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" _value "${_value}")
    set(${variable_name} "${_value}" PARENT_SCOPE)
endfunction()

set(_load_anchor [=[
            audioEngine->setBypassed (file->getBoolValue ("enhancerBypassed", false));
            audioEngine->setEngineEnabled (file->getBoolValue ("engineEnabled", true));
]=])
set(_load_replacement [=[
            audioEngine->setBypassed (file->getBoolValue ("enhancerBypassed", false));
            audioEngine->setEngineEnabled (file->getBoolValue ("engineEnabled", true));

            audioEngine->setMusicPresetIndex (file->getIntValue (
                "musicPresetIndex", audioEngine->getMusicPresetIndex()));
            audioEngine->setMusicEnhance (static_cast<float> (file->getDoubleValue (
                "musicEnhance", audioEngine->getMusicEnhance())));
            audioEngine->setMusicSmartBass (static_cast<float> (file->getDoubleValue (
                "musicSmartBass", audioEngine->getMusicSmartBass())));
            audioEngine->setMusicSmartTreble (static_cast<float> (file->getDoubleValue (
                "musicSmartTreble", audioEngine->getMusicSmartTreble())));
            audioEngine->setMusicVocalBody (static_cast<float> (file->getDoubleValue (
                "musicVocalBody", audioEngine->getMusicVocalBody())));
            audioEngine->setMusicStereoMagic (static_cast<float> (file->getDoubleValue (
                "musicStereoMagic", audioEngine->getMusicStereoMagic())));

            audioEngine->setMonitorGainDb (static_cast<float> (file->getDoubleValue (
                "monitorGainDb", 0.0)));
            audioEngine->setMonitorMuted (file->getBoolValue ("monitorMuted", true));
            audioEngine->setMonitorSource (
                file->getIntValue ("monitorSource", 0) == 1
                    ? LiveAudioEngine::MonitorSource::musicCue
                    : LiveAudioEngine::MonitorSource::program);
]=])
sc220_state_replace_once(_app "load monitor and music settings"
    "${_load_anchor}" "${_load_replacement}")

set(_initialise_anchor [=[
        audioEngine->initialise (deviceState.get());
]=])
set(_initialise_replacement [=[
        audioEngine->initialise (deviceState.get());
        if (auto* file = properties.getUserSettings())
        {
            const auto monitorDevice = file->getValue ("monitorDevice");
            if (monitorDevice.isNotEmpty())
                audioEngine->selectMonitorOutputDevice (monitorDevice);
        }
]=])
sc220_state_replace_once(_app "restore physical monitor device"
    "${_initialise_anchor}" "${_initialise_replacement}")

set(_save_anchor [=[
            file->setValue ("enhancerBypassed", audioEngine->isBypassed());
            file->setValue ("engineEnabled", audioEngine->isEngineEnabled());
            file->saveIfNeeded();
]=])
set(_save_replacement [=[
            file->setValue ("enhancerBypassed", audioEngine->isBypassed());
            file->setValue ("engineEnabled", audioEngine->isEngineEnabled());

            file->setValue ("musicPresetIndex", audioEngine->getMusicPresetIndex());
            file->setValue ("musicEnhance", audioEngine->getMusicEnhance());
            file->setValue ("musicSmartBass", audioEngine->getMusicSmartBass());
            file->setValue ("musicSmartTreble", audioEngine->getMusicSmartTreble());
            file->setValue ("musicVocalBody", audioEngine->getMusicVocalBody());
            file->setValue ("musicStereoMagic", audioEngine->getMusicStereoMagic());

            const auto monitorStatus = audioEngine->getStatus();
            file->setValue ("monitorDevice", monitorStatus.monitorDevice);
            file->setValue ("monitorGainDb", audioEngine->getMonitorGainDb());
            file->setValue ("monitorMuted", audioEngine->isMonitorMuted());
            file->setValue ("monitorSource",
                audioEngine->getMonitorSource() == LiveAudioEngine::MonitorSource::musicCue
                    ? 1 : 0);
            file->saveIfNeeded();
]=])
sc220_state_replace_once(_app "save monitor and music settings"
    "${_save_anchor}" "${_save_replacement}")

get_filename_component(_generated_directory "${SC220_APP_GENERATED_SOURCE}" DIRECTORY)
file(MAKE_DIRECTORY "${_generated_directory}")
file(WRITE "${SC220_APP_GENERATED_SOURCE}" "${_app}")
message(STATUS "SC220 Live broadcast-state source: ${SC220_APP_GENERATED_SOURCE}")

# The monitor engine, UI and persisted application now exist. Add selectable
# PC playback capture and anti-loop policy, then apply final visual polish.
include("${CMAKE_CURRENT_LIST_DIR}/GenerateSC220PcEndpointRouting.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/PolishSC220FinalUi.cmake")

# Final stream-selector authority: never display ordinal aliases such as
# "VB-CABLE 2" or "VB-CABLE 3". Preserve the exact currently enumerated
# Windows render-endpoint friendly names and select by that exact identity.
include("${CMAKE_CURRENT_LIST_DIR}/UseSC220RealStreamEndpoints.cmake")

# Voice-clean UI/order authority from Sonkupik. A later finalizer narrows the
# runtime policy to frozen-profile learning plus a learned-floor expander.
include("${CMAKE_CURRENT_LIST_DIR}/IntegrateSC220StaticNoiseClean.cmake")

# Runtime clock authority: publish the actual open-device sample rate and buffer
# size. Visual telemetry must never receive a cosmetic/default 0 Hz value.
include("${CMAKE_CURRENT_LIST_DIR}/FixSC220RuntimeClockStatus.cmake")

# First repair any legacy analyzer routing so the proven visualizer restore can
# consume a known post-master source.
include("${CMAKE_CURRENT_LIST_DIR}/RestoreSC220ProgrammeAnalyzerRoute.cmake")

# Final audio policy: Learn is explicit/frozen, normal programme audio does not
# run the spectral workspace, and PC-source/Monitor self-routing is rejected.
include("${CMAKE_CURRENT_LIST_DIR}/FinalizeSC220NaturalLivePath.cmake")

# Restore the previously proven responsive post-limiter visualizer. This removes
# the queued ScopeTap/32-band FFT lifecycle and uses atomic 14-band telemetry.
include("${CMAKE_CURRENT_LIST_DIR}/RebuildSC220ImpactVisualizer.cmake")

# Hardware-test P3 authority. This pass restores explicit routing, direct
# frozen-profile Noise controls, independent Dual Mono and live LUFS-M.
include("${CMAKE_CURRENT_LIST_DIR}/FinalizeSC220LiveUxP3.cmake")

# P4 keeps the approved P3 console/visualizer intact while replacing raw-peak
# ducking with sustained speech presence and cleaning the loudness dial.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P4SmartDucking.cmake")

# P5 is the final hardware-polish pass: stronger/faster silence cleanup, friendly
# endpoint/product wording, aligned mute controls and the supplied SVG fader cap.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P5ConsolePolish.cmake")

# P6A is UI-only: optically centre the fader cap, use the supplied PC Audio
# headphones artwork, rebalance PC Audio vertical spacing and animate active MUTE.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P6AUiPolish.cmake")

# P6B keeps LEARN frozen/non-adaptive while adding a zero-latency upper-band hiss
# suppressor and replaces P6A's clipped outer glow with one digital-mixer MUTE shape.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P6BNoiseCleanup.cmake")

# P6C is UI-only: replace loose DSP/Smart-Protect dot labels with compact glowing
# status chips that make active/bypass state readable at a glance.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P6CStatusChips.cmake")

# P7 reduces default footprint and visual weight without removing any operator
# control. It runs last so the compact grid describes the exact final surface.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P7CompactPleasant.cmake")

# P8 is presentation-only and runs last: embedded typography, quiet copy, and
# collision-free top rows for Input, Loudness, Stream, and Monitor.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P8PremiumAlignment.cmake")

# P9 establishes the graphite/cyan digital-console chassis across Input,
# Signature, Stream, Monitor, controls, meters, and readouts.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P9DigitalConsoleStyle.cmake")

# P10 consumes the annotated runtime audit: alpha product art, reclaimed input
# space, aligned source rows, unified button heights, and one enhancer card.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P10AnnotatedConsoleRefinement.cmake")

# P11 is the final native digital-mixer UI/FX authority after all legacy polish.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P11DigitalMixerFxWorkflow.cmake")

# P12 is the only final production authority for free-public mode + mixer UX.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P12FreeDigitalMixer.cmake")

# P13 re-styles the final effective native mixer while preserving controls.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P13ProDigitalMixerSurface.cmake")

# P14 implements ASIO-first and a separately clocked best-effort broadcast bus.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P14AsioFirstBroadcast.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/SC220P19AsioRecovery.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/SC220P22TelemetryWorker.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/SC220P23Session.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/SC220P24Qualification.cmake")
# P25: share one post-duck music lane; remove the historical duplicate cue bus.
include("${CMAKE_CURRENT_LIST_DIR}/SC220P25Routing.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/SC220ConsoleArtwork.cmake")

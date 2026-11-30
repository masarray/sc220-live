# Reconcile draft PR #9 against the actual P24-generated callback, rather
# than cherry-picking its historical intermediate generator. The PC buffer is
# still intact after voiceBlock.addFrom and may feed AUX directly.
file(READ "${SC220_ENGINE_GENERATED_SOURCE}" _engine)
function(p25_route_once before after)
    string(FIND "${_engine}" "${before}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "P25 missing historical cue anchor: ${before}")
    endif()
    string(REPLACE "${before}" "${after}" result "${_engine}")
    set(_engine "${result}" PARENT_SCOPE)
endfunction()
p25_route_once([=[        || pcAudioBuffer.getNumSamples() < numSamples
        || musicCueBuffer.getNumSamples() < numSamples)]=]
               [=[        || pcAudioBuffer.getNumSamples() < numSamples)]=])
p25_route_once([=[    juce::AudioBuffer<float> musicCueBlock (musicCueBuffer.getArrayOfWritePointers(),
                                            processingChannels, numSamples);]=] "")
p25_route_once("    musicCueBlock.clear();\n" "")
p25_route_once([=[        for (int channel = 0; channel < processingChannels; ++channel)
            musicCueBlock.copyFrom (channel, 0, musicBlock, channel, 0, numSamples);]=] "")
p25_route_once("        musicCueBlock.applyGainRamp (0, numSamples, pcFaderStart, pcFaderEnd);\n" "")
p25_route_once("monitorOutput.push (musicCueBlock, numSamples)" "monitorOutput.push (musicBlock, numSamples)")
p25_route_once("    musicCueBuffer.setSize (channels, blockSize, false, true, false);\n" "")
p25_route_once("    musicCueBuffer.clear();\n" "")
p25_route_once("protected stream mix; Music Cue hears enhanced PC music before ducking."
               "protected stream mix; Music Cue hears the same post-fader, post-duck music lane.")
p25_route_once([=[        // Program audio receives its own ASK-P Signature pass. Music Cue takes
        // the enhanced, user-fader level before voice ducking; Program keeps the
        // same tone and fader but applies the voice-priority gain envelope.]=]
               [=[        // Shared PC music lane: Signature and inserts, then one fader/duck ramp.
        // Both AUX Music Cue and programme use this same music-only signal.]=])
foreach(forbidden IN ITEMS "musicCueBuffer" "musicCueBlock")
    string(FIND "${_engine}" "${forbidden}" found)
    if(NOT found EQUAL -1)
        message(FATAL_ERROR "P25 duplicate Music Cue path remains: ${forbidden}")
    endif()
endforeach()
file(WRITE "${SC220_ENGINE_GENERATED_SOURCE}" "${_engine}")
message(STATUS "SC220 P25: shared post-duck Music Cue, no extra buffer or gain pass")

# P22 final production authority: retain the exact previous meter DSP, move
# its reset and processing into a secondary worker, after all legacy passes.
file(READ "${SC220_ENGINE_GENERATED_SOURCE}" _engine)
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)

function(p22_once var anchor replacement)
    set(value "${${var}}")
    string(FIND "${value}" "${anchor}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "P22 anchor missing: ${anchor}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" value "${value}")
    set(${var} "${value}" PARENT_SCOPE)
endfunction()

# Extract the existing generated reset (only single-line loops in its body).
set(resetStart "    if (loudnessResetRequested.exchange (false, std::memory_order_acq_rel))")
string(FIND "${_engine}" "${resetStart}" resetPos)
if(resetPos EQUAL -1)
    message(FATAL_ERROR "P22 loudness reset anchor missing")
endif()
string(SUBSTRING "${_engine}" ${resetPos} -1 resetTail)
string(FIND "${resetTail}" "\n    }" resetEnd)
if(resetEnd EQUAL -1)
    message(FATAL_ERROR "P22 loudness reset end missing")
endif()
math(EXPR resetLength "${resetEnd} + 6")
string(SUBSTRING "${resetTail}" 0 ${resetLength} resetBlock)
string(REPLACE "${resetStart}" "    if (reset)" workerReset "${resetBlock}")
p22_once(_engine "${resetBlock}" "    const bool resetTelemetry = loudnessResetRequested.exchange (false, std::memory_order_acq_rel);")

# The existing post-limiter metering range is deliberately moved unchanged.
string(FIND "${_engine}" "    programmeBandTelemetry.process (" meterBegin)
string(FIND "${_engine}" "    updateMeters (voiceBlock, preLimiterPeakDb);" meterEnd)
if(meterBegin EQUAL -1 OR meterEnd LESS_EQUAL meterBegin)
    message(FATAL_ERROR "P22 post-limiter telemetry range missing")
endif()
math(EXPR meterLength "${meterEnd} - ${meterBegin}")
string(SUBSTRING "${_engine}" ${meterBegin} ${meterLength} meterBlock)
foreach(required IN ITEMS "truePeakOversampler.processSamplesUp" "loudnessIntegrator.processFrame" "loudnessReady.store")
    string(FIND "${meterBlock}" "${required}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "P22 telemetry range incomplete: ${required}")
    endif()
endforeach()
p22_once(_engine "${meterBlock}" [=[
    programmeTelemetry.push (voiceBlock.getReadPointer (0),
                             voiceBlock.getReadPointer (1), numSamples, resetTelemetry);

]=])

# Device start/stop are JUCE callback lifecycle boundaries, not the realtime
# IO callback. Join only there, before preparing/releasing shared DSP state.
p22_once(_engine "    programmeBandTelemetry.prepare (sampleRate);"
                 "    programmeTelemetry.stop();\n    programmeBandTelemetry.prepare (sampleRate);")
p22_once(_engine "    publishLatencyEstimate();\n    running.store (true);" [=[
    callbackProfile.reset();
    programmeTelemetry.start (sampleRate, blockSize,
        [this] (float* left, float* right, int frames, bool reset) noexcept
        { processProgrammeTelemetry (left, right, frames, reset); });
    publishLatencyEstimate();
    running.store (true);]=])
p22_once(_engine [=[
void LiveAudioEngine::audioDeviceStopped()
{
    running.store (false, std::memory_order_release);
    deviceOpen.store (false, std::memory_order_release);]=] [=[
void LiveAudioEngine::audioDeviceStopped()
{
    running.store (false, std::memory_order_release);
    deviceOpen.store (false, std::memory_order_release);
    programmeTelemetry.stop();]=])
p22_once(_engine "    deviceManager.closeAudioDevice();\n    voiceEnhancerBridge.release();"
                 "    deviceManager.closeAudioDevice();\n    programmeTelemetry.stop();\n    voiceEnhancerBridge.release();")
set(workerMethod "void LiveAudioEngine::processProgrammeTelemetry (float* left, float* right, int numSamples, bool reset) noexcept\n{\n    juce::ScopedNoDenormals noDenormals;\n    constexpr int processingChannels = 2;\n    float* channels[] = { left, right };\n    juce::AudioBuffer<float> voiceBlock (channels, processingChannels, numSamples);\n    if (reset) programmeBandTelemetry.reset();\n${workerReset}\n\n${meterBlock}}\n\n")
p22_once(_engine "void LiveAudioEngine::clearOutputs (" "${workerMethod}void LiveAudioEngine::clearOutputs (")

# A dropped block invalidates the current programme history immediately.
# The worker resets and republishes after the first continuous new block.
p22_once(_engine [=[
    status.loudnessLufs = loudnessLufs.load();
    status.truePeakDbtp = truePeakDbtp.load();
    status.loudnessElapsedSeconds = loudnessElapsedSeconds.load();
    status.loudnessReady = loudnessReady.load();]=] [=[
    status.telemetryAvailable = programmeTelemetry.available();
    status.telemetryDroppedBlocks = programmeTelemetry.droppedBlocks();
    const auto telemetryEpoch = programmeTelemetry.generation();
    if (programmeTelemetry.valid())
    {
        status.loudnessLufs = loudnessLufs.load();
        status.truePeakDbtp = truePeakDbtp.load();
        status.loudnessElapsedSeconds = loudnessElapsedSeconds.load();
        status.loudnessReady = loudnessReady.load();
        status.telemetryValid = programmeTelemetry.valid()
            && telemetryEpoch == programmeTelemetry.generation();
    }
    if (! status.telemetryValid)
    {
        status.loudnessLufs = status.truePeakDbtp = -120.0f;
        status.loudnessElapsedSeconds = 0.0f;
        status.loudnessReady = false;
    }]=])
p22_once(_engine "    status.callbackPeakPercent = callbackPeakPercent.load();" [=[
    status.callbackPeakPercent = callbackPeakPercent.load();
    const auto deadline = callbackProfile.snapshot();
    status.callbackP95Percent = deadline.p95;
    status.callbackP99Percent = deadline.p99;
    status.callbackMaximumPercent = deadline.maximum;
    status.callbackProfileSamples = deadline.count;]=])
string(REPLACE "std::chrono::high_resolution_clock::now()" "std::chrono::steady_clock::now()" _engine "${_engine}")
p22_once(_engine "    if (blockCpu >= 100.0f)" "    callbackProfile.record (blockCpu);\n    if (blockCpu >= 100.0f)")

# Preserve compact controls and visibly flag incomplete meter history. Hide
# stale momentary/analyzer data while the new measurement epoch is pending.
p22_once(_ui "void updateFromTelemetry()" "void updateFromTelemetry (bool valid)")
p22_once(_ui "const bool available = programmeBandTelemetry.read (rawDb, generation);"
             "const bool available = valid && programmeBandTelemetry.read (rawDb, generation);")
p22_once(_ui "spectrumDisplay->updateFromTelemetry();" "spectrumDisplay->updateFromTelemetry (lastStatus.telemetryValid);")
p22_once(_ui "sc220P3RuntimeState.momentaryLufs.load()" "(lastStatus.telemetryValid ? sc220P3RuntimeState.momentaryLufs.load() : -120.0f)")
# Keep the compact footer readable: P99 rather than a second long CPU label.
p22_once(_ui [=["CPU " + juce::String (lastStatus.cpuPercent, 1) + "%  "]=]
             [=["CPU " + juce::String (lastStatus.cpuPercent, 1) + "% P99 " + juce::String (lastStatus.callbackP99Percent, 0) + "%  "]=])
p22_once(_ui "    const juce::String health = asioHealth + \"  \"" [=[
    const juce::String meterHealth = lastStatus.running && ! lastStatus.telemetryAvailable
        ? "MTR OFF  " : lastStatus.telemetryDroppedBlocks > 0 ? "MTR GAP  " : "";
    const juce::String health = asioHealth + "  " + meterHealth]=])

file(WRITE "${SC220_ENGINE_GENERATED_SOURCE}" "${_engine}")
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P22: nonblocking programme telemetry and callback deadline profile")

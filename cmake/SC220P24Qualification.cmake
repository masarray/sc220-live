# P24 physical acceptance evidence. All collection runs on the existing
# message-thread watchdog, not the audio callback or the visible UI timer.
file(READ "${SC220_ENGINE_GENERATED_SOURCE}" _engine)
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)
function(p24_once var anchor replacement)
    set(value "${${var}}")
    string(FIND "${value}" "${anchor}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "P24 anchor missing: ${anchor}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" value "${value}")
    set(${var} "${value}" PARENT_SCOPE)
endfunction()
p24_once(_engine "    callbackProfile.reset();" "    callbackProfile.reset();\n    qualificationDeviceEpoch.fetch_add (1, std::memory_order_release);")
p24_once(_engine "    collectRetiredFx(); // Existing message-thread timer, no additional worker."
                 "    collectRetiredFx(); // Existing message-thread timer, no additional worker.\n    if (qualificationTrace.active()) sampleQualificationTrace();")
set(_methods [=[
bool LiveAudioEngine::startQualificationTrace()
{
    if (! qualificationTrace.start()) return false;
    sampleQualificationTrace();
    return true;
}

void LiveAudioEngine::stopQualificationTrace()
{
    if (qualificationTrace.active()) sampleQualificationTrace();
    qualificationTrace.stop();
}

bool LiveAudioEngine::saveQualificationTrace (const juce::File& destination)
{
    if (qualificationTrace.active() || ! qualificationTrace.hasData()) return false;
    const auto csv = qualificationTrace.csv (SC220_BUILD_COMMIT);
    if (! destination.replaceWithText (juce::String::fromUTF8 (csv.data(), static_cast<int> (csv.size()))))
        return false;
    qualificationTrace.discard(); // Only clear after successful write.
    return true;
}

void LiveAudioEngine::sampleQualificationTrace()
{
    HardwareQualificationTrace::Row r;
    const auto epoch = qualificationDeviceEpoch.load (std::memory_order_acquire);
    const auto s = getStatus();
    const auto bc = broadcastOutput.getStatus();
    const auto aux = monitorOutput.getStatus();
    auto* device = deviceManager.getCurrentAudioDevice();
    r.epoch = epoch;
    r.heartbeat = completedAudioCallbacks.load (std::memory_order_relaxed);
    r.profileCount = s.callbackProfileSamples;
    r.rate = s.sampleRate; r.block = s.bufferSize;
    r.running = s.running; r.asio = device != nullptr && device->getTypeName().equalsIgnoreCase ("ASIO");
    r.enabled = isEngineEnabled(); r.live = ! isOutputMuted();
    r.recoveryPending = s.asioRecoveryPending; r.callbackBusy = s.asioCallbackBusy;
    r.retries = s.asioRecoveryAttempts; r.misses = s.callbackDeadlineMisses; r.dropouts = s.dropouts;
    r.cpu = s.cpuPercent; r.p95 = s.callbackP95Percent;
    r.p99 = s.callbackP99Percent; r.maximum = s.callbackMaximumPercent;
    r.telemetryValid = s.telemetryValid; r.telemetryDrops = s.telemetryDroppedBlocks;
    r.pcEnabled = isPcAudioEnabled(); r.pcRunning = s.pcLoopbackRunning;
    r.pcPrimed = s.pcCapturePrimed; r.pcLoopBlocked = s.pcAudioLoopBlocked;
    r.pcBuffered = s.pcCaptureBufferedSamples; r.pcUnder = s.pcUnderflows;
    r.pcOver = s.pcOverflows; r.pcPpm = s.pcCaptureDriftPpm;
    r.bcRunning = bc.running; r.bcPrimed = bc.primed; r.bcRate = bc.sampleRate;
    r.bcBuffered = bc.bufferedSamples; r.bcPadding = bc.endpointPaddingFrames;
    r.bcUnder = bc.underflows; r.bcOver = bc.overflows; r.bcReconnects = bc.reconnects;
    r.bcPpm = bc.driftCorrectionPpm; r.broadcastGain = getBroadcastGainDb();
    r.auxRunning = aux.running; r.auxPrimed = aux.primed;
    r.auxUnder = aux.underflows; r.auxOver = aux.overflows; r.auxPpm = aux.driftCorrectionPpm;
    for (int channel = 0; channel < 2; ++channel)
        for (int slot = 0; slot < fxSlotsPerChannel; ++slot)
            if (hasChannelFx (channel, slot))
            {
                const int bit = 1 << (channel * fxSlotsPerChannel + slot);
                r.loadedMask |= bit;
                if (! isChannelFxBypassed (channel, slot)) r.enabledMask |= bit;
            }
    // Reject a sample straddling a device reprepare; timestamps expose gaps.
    if (epoch == qualificationDeviceEpoch.load (std::memory_order_acquire))
        qualificationTrace.append (r);
}

]=])
p24_once(_engine "void LiveAudioEngine::timerCallback()\n{" "${_methods}void LiveAudioEngine::timerCallback()\n{")
p24_once(_ui [=[
void SC220MainComponent::showSettingsMenu()
{
    showAudioSettings();
}
]=] [=[
void SC220MainComponent::showSettingsMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Audio Setup...");
    menu.addSeparator();
    const bool active = audioEngine.isQualificationTraceActive();
    const bool stored = audioEngine.hasQualificationTrace();
    menu.addItem (2, "Start hardware diagnostics", ! active && ! stored);
    menu.addItem (3, "Stop and save diagnostics...", active || stored);
    menu.addItem (4, "Discard diagnostics", stored && ! active);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&settingsButton),
        [safe = juce::Component::SafePointer<SC220MainComponent> (this)] (int selected)
        {
            if (safe == nullptr) return;
            if (selected == 1) safe->showAudioSettings();
            else if (selected == 2)
            {
                if (! safe->audioEngine.startQualificationTrace())
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                        "Hardware diagnostics", "Could not start capture.");
                else safe->repaint();
            }
            else if (selected == 3)
            {
                safe->audioEngine.stopQualificationTrace();
                safe->exportQualificationTrace();
            }
            else if (selected == 4) safe->audioEngine.discardQualificationTrace();
        });
}

void SC220MainComponent::exportQualificationTrace()
{
    qualificationChooser = std::make_unique<juce::FileChooser> (
        "Save SC220 hardware diagnostics",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("SC220-hardware-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + ".csv"),
        "*.csv");
    qualificationChooser->launchAsync (juce::FileBrowserComponent::saveMode
        | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<SC220MainComponent> (this)] (const juce::FileChooser& chooser)
        {
            if (safe == nullptr || chooser.getResult() == juce::File()) return;
            if (! safe->audioEngine.saveQualificationTrace (chooser.getResult()))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Hardware diagnostics", "Could not save CSV. Capture retained for retry.");
        });
}
]=])
p24_once(_ui [=[    const juce::String health = asioHealth + "  " + meterHealth]=]
             [=[    const juce::String traceHealth = audioEngine.isQualificationTraceActive() ? "REC  "
        : audioEngine.hasQualificationTrace() ? "LOG  " : "";
    const juce::String health = traceHealth + asioHealth + "  " + meterHealth]=])
file(WRITE "${SC220_ENGINE_GENERATED_SOURCE}" "${_engine}")
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P24: bounded opt-in hardware trace and CSV export")

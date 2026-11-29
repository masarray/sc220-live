# P19 final production authority after legacy generators.
file(READ "${SC220_ENGINE_GENERATED_SOURCE}" _engine)
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)
function(p19_once variable label anchor replacement)
  set(s "${${variable}}")
  string(FIND "${s}" "${anchor}" pos)
  if(pos EQUAL -1)
    message(FATAL_ERROR "P19 missing production anchor: ${label}")
  endif()
  string(REPLACE "${anchor}" "${replacement}" s "${s}")
  set(${variable} "${s}" PARENT_SCOPE)
endfunction()
p19_once(_engine "saved ASIO authority"
[=[    auto error = deviceManager.initialise (2, 2, savedDeviceState, true);]=]
[=[    if (savedDeviceState != nullptr
        && savedDeviceState->getStringAttribute ("deviceType").equalsIgnoreCase ("ASIO")
        && (savedDeviceState->getStringAttribute ("audioOutputDeviceName").isNotEmpty()
            || savedDeviceState->getStringAttribute ("audioInputDeviceName").isNotEmpty()))
        setAsioTarget (std::make_unique<juce::XmlElement> (*savedDeviceState));
    auto error = deviceManager.initialise (2, 2, savedDeviceState, asioTarget == nullptr);]=])

p19_once(_engine "saved ASIO startup"
[=[    if (! looksLikeSc220InputName (activeInput))]=]
[=[    if (asioTarget == nullptr && ! looksLikeSc220InputName (activeInput))]=])

p19_once(_engine "watchdog lifetime"
[=[    return error.isEmpty();
}

void LiveAudioEngine::collectRetiredFx()]=]
[=[    if (asioTarget == nullptr)
        adoptAsioTarget();
    asioRecovery.reset (juce::Time::getMillisecondCounterHiRes(), completedAudioCallbacks.load());
    startTimer (500);
    return error.isEmpty();
}

void LiveAudioEngine::collectRetiredFx()]=])

p19_once(_engine "shutdown"
[=[void LiveAudioEngine::shutdown()
{]=]
[=[void LiveAudioEngine::shutdown()
{
    stopTimer();
    asioRecoveryPending.store (false);
    asioCallbackBusy.store (false);
    setAsioTarget (nullptr);]=])

p19_once(_engine "manual restart"
[=[void LiveAudioEngine::restartAudio()
{
    const auto setup = deviceManager.getAudioDeviceSetup();]=]
[=[void LiveAudioEngine::restartAudio()
{
    if (asioRecoveryBusy || asioSettingsOpen)
        return;
    if (asioTarget == nullptr)
        adoptAsioTarget();
    if (asioTarget != nullptr)
    {
        asioRecovery.requestNow (juce::Time::getMillisecondCounterHiRes());
        return;
    }
    const auto setup = deviceManager.getAudioDeviceSetup();]=])

p19_once(_engine "persist desired ASIO"
[=[    return deviceManager.createStateXml();
}

void LiveAudioEngine::audioDeviceIOCallbackWithContext (]=]
[=[    if (asioTarget != nullptr && ! asioSettingsOpen)
        return std::make_unique<juce::XmlElement> (*asioTarget);
    return deviceManager.createStateXml();
}

void LiveAudioEngine::audioDeviceIOCallbackWithContext (]=])

p19_once(_engine "callback completion heartbeat"
[=[        explicit CallbackLifetime (std::atomic<int>& count) noexcept : inFlight (count)
        { inFlight.fetch_add (1, std::memory_order_seq_cst); }
        ~CallbackLifetime() { inFlight.fetch_sub (1, std::memory_order_seq_cst); }
        std::atomic<int>& inFlight;
    } guard (audioCallbacksInFlight);]=]
[=[        CallbackLifetime (std::atomic<int>& count, std::atomic<std::uint32_t>& heartbeat) noexcept
            : inFlight (count), completed (heartbeat)
        { inFlight.fetch_add (1, std::memory_order_seq_cst); }
        ~CallbackLifetime()
        {
            completed.fetch_add (1, std::memory_order_relaxed);
            inFlight.fetch_sub (1, std::memory_order_seq_cst);
        }
        std::atomic<int>& inFlight;
        std::atomic<std::uint32_t>& completed;
    } guard (audioCallbacksInFlight, completedAudioCallbacks);]=])

p19_once(_engine "block unintended fallback"
[=[    if (! running.load() || ! engineEnabled.load() || numOutputChannels <= 0)]=]
[=[    if (! asioRouteAllowed.load (std::memory_order_acquire)
        || ! running.load() || ! engineEnabled.load() || numOutputChannels <= 0)]=])

p19_once(_engine "verify actual driver"
[=[    const auto sampleRate = device->getCurrentSampleRate();
    const auto blockSize = juce::jmax (64, device->getCurrentBufferSizeSamples());]=]
[=[    asioRouteAllowed.store (isAsioTargetDevice (device), std::memory_order_release);
    const auto sampleRate = device->getCurrentSampleRate();
    const auto blockSize = juce::jmax (64, device->getCurrentBufferSizeSamples());]=])

p19_once(_engine "mark stopped early"
[=[void LiveAudioEngine::audioDeviceStopped()
{]=]
[=[void LiveAudioEngine::audioDeviceStopped()
{
    running.store (false, std::memory_order_release);
    deviceOpen.store (false, std::memory_order_release);]=])

p19_once(_engine "telemetry"
[=[    status.deviceOpen = deviceOpen.load();]=]
[=[    status.deviceOpen = deviceOpen.load() && asioRouteAllowed.load();
    status.running = status.running && asioRouteAllowed.load();
    status.asioRecoveryAttempts = asioRecoveryAttempts.load();
    status.asioRecoveryPending = asioRecoveryPending.load();
    status.asioCallbackBusy = asioCallbackBusy.load();]=])

p19_once(_engine "recovery implementation"
[=[void LiveAudioEngine::audioDeviceError (const juce::String& errorMessage)
{
    const juce::ScopedLock lock (statusLock);
    lastError = errorMessage;
    ++dropoutCount;
}]=]
[=[void LiveAudioEngine::audioDeviceError (const juce::String&)
{
    // A transient notification is not a reason to interrupt a healthy stream.
    ++dropoutCount;
}

void LiveAudioEngine::setAsioTarget (std::unique_ptr<juce::XmlElement> target)
{
    asioTarget = std::move (target);
    juce::String expected;
    if (asioTarget != nullptr)
    {
        expected = asioTarget->getStringAttribute ("audioOutputDeviceName");
        if (expected.isEmpty()) expected = asioTarget->getStringAttribute ("audioInputDeviceName");
    }
    const juce::ScopedLock lock (statusLock);
    expectedAsioDriver = expected;
}

bool LiveAudioEngine::isAsioTargetDevice (juce::AudioIODevice* device) const
{
    if (device == nullptr) return false;
    const juce::ScopedLock lock (statusLock);
    return expectedAsioDriver.isEmpty()
        || (device->getTypeName().equalsIgnoreCase ("ASIO")
            && device->getName().equalsIgnoreCase (expectedAsioDriver));
}

void LiveAudioEngine::adoptAsioTarget()
{
    auto* device = deviceManager.getCurrentAudioDevice();
    if (device == nullptr || ! device->isOpen() || ! device->getTypeName().equalsIgnoreCase ("ASIO"))
    {
        setAsioTarget (nullptr);
        return;
    }
    const auto setup = deviceManager.getAudioDeviceSetup();
    auto target = std::make_unique<juce::XmlElement> ("DEVICESETUP");
    target->setAttribute ("deviceType", device->getTypeName());
    target->setAttribute ("audioInputDeviceName", setup.inputDeviceName);
    target->setAttribute ("audioOutputDeviceName", setup.outputDeviceName);
    target->setAttribute ("audioDeviceRate", setup.sampleRate);
    target->setAttribute ("audioDeviceBufferSize", setup.bufferSize);
    target->setAttribute ("audioDeviceInChans", device->getActiveInputChannels().toString (2));
    target->setAttribute ("audioDeviceOutChans", device->getActiveOutputChannels().toString (2));
    setAsioTarget (std::move (target));
}

bool LiveAudioEngine::beginAsioSettings()
{
    if (asioRecoveryBusy || asioSettingsOpen) return false;
    asioSettingsOpen = true;
    const auto before = deviceManager.createStateXml();
    asioSettingsBeforeXml = before != nullptr ? before->toString() : juce::String();
    {
        const juce::ScopedLock lock (statusLock);
        expectedAsioDriver.clear();
    }
    // Do not unmute an already rejected fallback merely by opening settings.
    return true;
}

void LiveAudioEngine::endAsioSettings()
{
    if (! asioSettingsOpen) return;
    asioSettingsOpen = false;
    const auto after = deviceManager.createStateXml();
    const auto afterXml = after != nullptr ? after->toString() : juce::String();
    if (afterXml != asioSettingsBeforeXml || asioTarget == nullptr)
        adoptAsioTarget(); // Explicit successful change or OFF.
    else
        setAsioTarget (std::make_unique<juce::XmlElement> (*asioTarget));
    asioSettingsBeforeXml.clear();
    // A settings visit without a new choice must not silently abandon the
    // disconnected ASIO target or unmute an unintended fallback device.
    asioRouteAllowed.store (asioTarget == nullptr
        || isAsioTargetDevice (deviceManager.getCurrentAudioDevice()),
        std::memory_order_release);
    asioRecovery.reset (juce::Time::getMillisecondCounterHiRes(), completedAudioCallbacks.load());
    asioRecoveryPending.store (asioTarget != nullptr
        && ! isAsioTargetDevice (deviceManager.getCurrentAudioDevice()));
    asioCallbackBusy.store (false);
}

void LiveAudioEngine::timerCallback()
{
    collectRetiredFx(); // Existing message-thread timer, no additional worker.
    if (! callbackRegistered.load() || asioSettingsOpen || asioRecoveryBusy)
        return;
    auto* device = deviceManager.getCurrentAudioDevice();
    if (asioTarget == nullptr)
    {
        if (device != nullptr && running.load() && device->isOpen()
            && device->getTypeName().equalsIgnoreCase ("ASIO"))
        {
            adoptAsioTarget();
            asioRecovery.reset (juce::Time::getMillisecondCounterHiRes(), completedAudioCallbacks.load());
        }
        return;
    }
    const bool sameRoute = isAsioTargetDevice (device);
    const bool ready = sameRoute && running.load (std::memory_order_acquire)
        && device->isOpen() && device->isPlaying()
        && asioRouteAllowed.load (std::memory_order_acquire);
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto action = asioRecovery.tick (now, completedAudioCallbacks.load (std::memory_order_relaxed),
        ready, audioCallbacksInFlight.load (std::memory_order_seq_cst) != 0,
        juce::jmax (3000.0, 8000.0 * currentBufferSize.load() / juce::jmax (1.0, currentSampleRate.load())));
    asioCallbackBusy.store (action == AsioRecoveryPolicy::Action::callbackBusy);
    if (action == AsioRecoveryPolicy::Action::none)
    {
        // An open driver is not proof of recovery; require a completed callback.
        if (asioRecovery.observedProgress()) asioRecoveryPending.store (false);
        else if (! ready) asioRecoveryPending.store (true);
        return;
    }
    asioRecoveryPending.store (true);
    if (action != AsioRecoveryPolicy::Action::reopen)
        return;
    const juce::ScopedValueSetter<bool> busy (asioRecoveryBusy, true);
    asioRecoveryAttempts.fetch_add (1);
    // Serialize native device mutations with Audio Setup on message thread.
    // Never hold statusLock across driver calls.
    deviceManager.closeAudioDevice();
    const auto error = deviceManager.initialise (2, 2, asioTarget.get(), false);
    if (! isAsioTargetDevice (deviceManager.getCurrentAudioDevice()))
    {
        asioRouteAllowed.store (false, std::memory_order_release);
        deviceManager.closeAudioDevice();
    }
    refreshDeviceStatus();
    asioRecovery.attempted (juce::Time::getMillisecondCounterHiRes(), completedAudioCallbacks.load());
    {
        const juce::ScopedLock lock (statusLock);
        if (error.isNotEmpty()) lastError = "ASIO reconnect: " + error;
        else if (! running.load()) lastError = "ASIO reconnect: awaiting selected device.";
        else if (lastError.startsWith ("ASIO reconnect:")) lastError.clear();
    }
}]=])

p19_once(_ui "settings arbitration"
[=[    auto* selector = new juce::AudioDeviceSelectorComponent (
        audioEngine.getDeviceManager(), 1, 2, 1, 2, false, false, true, false);]=]
[=[    if (! audioEngine.beginAsioSettings())
        return;
    struct RecoveryAwareSelector final : public juce::AudioDeviceSelectorComponent
    {
        RecoveryAwareSelector (juce::AudioDeviceManager& manager, std::function<void()> onClose)
            : juce::AudioDeviceSelectorComponent (manager, 1, 2, 1, 2, false, false, true, false),
              closed (std::move (onClose)) {}
        ~RecoveryAwareSelector() override { closed(); }
        std::function<void()> closed;
    };
    auto* selector = new RecoveryAwareSelector (audioEngine.getDeviceManager(),
        [safe = juce::Component::SafePointer<SC220MainComponent> (this)]
        {
            if (auto* owner = safe.getComponent()) owner->audioEngine.endAsioSettings();
        });]=])

p19_once(_ui "recovery telemetry"
[=[    const juce::String health = "ASIO " + juce::String (latencyMs, 1) + " ms  "]=]
[=[    const juce::String asioHealth = lastStatus.asioCallbackBusy ? "ASIO STALLED"
        : lastStatus.asioRecoveryPending ? "ASIO RETRY " + juce::String (lastStatus.asioRecoveryAttempts)
        : "ASIO " + juce::String (latencyMs, 1) + " ms";
    const juce::String health = asioHealth + "  "]=])

file(WRITE "${SC220_ENGINE_GENERATED_SOURCE}" "${_engine}")
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P19: ASIO watchdog, exact-device retry and explicit settings authority")

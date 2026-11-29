# P23 final generated app and UI authority. Restore signature after parameter
# binding, before the first callback; snapshot FX only during final shutdown.
file(READ "${SC220_APP_GENERATED_SOURCE}" _app)
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)
function(p23_once var anchor replacement)
    set(value "${${var}}")
    string(FIND "${value}" "${anchor}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "P23 anchor missing: ${anchor}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" value "${value}")
    set(${var} "${value}" PARENT_SCOPE)
endfunction()

# Move only plugin-dependent controls; routing and scalar mixer settings still
# load before device startup. Preserve original settings keys and defaults.
function(p23_extract first last out)
    string(FIND "${_app}" "${first}" begin)
    string(FIND "${_app}" "${last}" end)
    if(begin EQUAL -1 OR end LESS_EQUAL begin)
        message(FATAL_ERROR "P23 signature restore range missing")
    endif()
    string(SUBSTRING "${_app}" ${end} -1 tail)
    string(FIND "${tail}" ");\n" lineEnd)
    if(lineEnd EQUAL -1)
        message(FATAL_ERROR "P23 signature restore end missing")
    endif()
    math(EXPR length "${end} - ${begin} + ${lineEnd} + 3")
    string(SUBSTRING "${_app}" ${begin} ${length} block)
    string(REPLACE "${block}" "" _app "${_app}")
    set(_app "${_app}" PARENT_SCOPE)
    set(${out} "${block}" PARENT_SCOPE)
endfunction()
p23_extract("            audioEngine->setPresetIndex (file->getIntValue"
            "            audioEngine->setStereoMagic (" voiceRestore)
p23_extract("            audioEngine->setMusicPresetIndex (file->getIntValue"
            "            audioEngine->setMusicStereoMagic (" musicRestore)
set(restore [=[
        std::unique_ptr<juce::XmlElement> rackSession;
        if (auto* file = properties.getUserSettings())
        {
            const auto raw = file->getValue ("fxRackSession");
            if (raw.isNotEmpty())
            {
                if (raw.length() <= FxSessionState::maxDocumentChars)
                    rackSession = juce::XmlDocument::parse (raw);
                if (! FxSessionState::valid (rackSession.get()))
                {
                    // Preserve an unreadable/future session rather than losing it.
                    if (file->getValue ("fxRackSessionRecovery").isEmpty())
                        file->setValue ("fxRackSessionRecovery", raw);
                    rackSession.reset();
                    juce::Logger::writeToLog ("SC220: FX session unreadable; factory rack used");
                }
            }
        }
        audioEngine->initialise (deviceState.get(), rackSession.get(), [this]
        {
            if (auto* file = properties.getUserSettings())
            {
]=])
string(APPEND restore "\n${voiceRestore}${musicRestore}" [=[
                const bool legacyBypass = file->getBoolValue ("enhancerBypassed", false);
                audioEngine->setVoiceEnhancerBypassed (file->getBoolValue ("voiceEnhancerBypassed", legacyBypass));
                audioEngine->setMusicEnhancerBypassed (file->getBoolValue ("musicEnhancerBypassed", legacyBypass));
            }
        });]=])
p23_once(_app "        audioEngine->initialise (deviceState.get());" "${restore}")
p23_once(_app [=[        saveState();
        miniWindow.reset();
        trayIcon.reset();
        mainWindow.reset();]=] [=[
        miniWindow.reset();
        trayIcon.reset();
        mainWindow.reset(); // All plugin editors destroyed before state capture.
        saveState();]=])
# Scalar Signature saves must not overwrite user data with fallback values
# when the pinned VST3 could not be loaded at startup.
function(p23_guard_save first last bridge)
    string(FIND "${_app}" "${first}" begin)
    string(FIND "${_app}" "${last}" end)
    if(begin EQUAL -1 OR end LESS_EQUAL begin)
        message(FATAL_ERROR "P23 Signature save range missing")
    endif()
    string(SUBSTRING "${_app}" ${end} -1 tail)
    string(FIND "${tail}" ");\n" lineEnd)
    if(lineEnd EQUAL -1)
        message(FATAL_ERROR "P23 Signature save end missing")
    endif()
    math(EXPR length "${end} - ${begin} + ${lineEnd} + 3")
    string(SUBSTRING "${_app}" ${begin} ${length} block)
    string(REPLACE "${block}" "            if (audioEngine->${bridge}().isLoaded())\n            {\n${block}            }\n" _app "${_app}")
    set(_app "${_app}" PARENT_SCOPE)
endfunction()
# Voice presetIndex is not adjacent to the five macro values; guard it alone.
p23_once(_app [=[            file->setValue ("presetIndex", audioEngine->getPresetIndex());]=]
              [=[            if (audioEngine->getVoiceEnhancerBridge().isLoaded())
                file->setValue ("presetIndex", audioEngine->getPresetIndex());]=])
p23_guard_save("            file->setValue (\"enhance\","
               "            file->setValue (\"stereoMagic\"," getVoiceEnhancerBridge)
p23_guard_save("            file->setValue (\"musicPresetIndex\","
               "            file->setValue (\"musicStereoMagic\"," getMusicEnhancerBridge)
p23_once(_app [=[            file->setValue ("enhancerBypassed", audioEngine->isBypassed());]=] [=[
            file->setValue ("enhancerBypassed", audioEngine->isBypassed());
            file->setValue ("voiceEnhancerBypassed", audioEngine->isVoiceEnhancerBypassed());
            file->setValue ("musicEnhancerBypassed", audioEngine->isMusicEnhancerBypassed());]=])
p23_once(_app [=[            file->saveIfNeeded();]=] [=[
            if (auto session = audioEngine->captureFxSessionForShutdown())
                file->setValue ("fxRackSession", session->toString());
            else
                juce::Logger::writeToLog ("SC220: FX snapshot failed; previous rack retained");
            if (! file->saveIfNeeded())
                juce::Logger::writeToLog ("SC220: session settings could not be saved");]=])

# Preserve unavailable records visibly and permit retry or deliberate removal.
p23_once(_ui [=[            const bool loaded = name.isNotEmpty();]=] [=[
            const bool loaded = name.isNotEmpty();
            const auto missing = audioEngine.getMissingChannelFxName (channel, slot);]=])
p23_once(_ui [=[(loaded ? name : juce::String ("+ LOAD VST3"))]=]
             [=[(loaded ? name : missing.isNotEmpty() ? juce::String ("MISSING FX") : juce::String ("+ LOAD VST3"))]=])
p23_once(_ui [=[: "Click to browse for a .vst3 effect.");]=]
             [=[: missing.isNotEmpty() ? "Unavailable: " + missing + ". Use ... to retry or remove."
                                                 : "Click to browse for a .vst3 effect.");]=])
p23_once(_ui [=[    menu.addItem (5, "Remove effect", loaded);]=] [=[
    const bool missing = audioEngine.getMissingChannelFxName (channel, slot).isNotEmpty();
    menu.addItem (9, "Retry saved effect", missing);
    menu.addItem (5, "Remove effect", loaded || missing);]=])
p23_once(_ui [=[            else if (selected == 2) safe->chooseChannelInsert (channel, slot);]=] [=[
            else if (selected == 9)
            {
                const auto error = safe->audioEngine.retryChannelFx (channel, slot);
                if (error.isNotEmpty())
                    juce::AlertWindow::showMessageBoxAsync (
                        juce::MessageBoxIconType::WarningIcon, "Saved VST3 unavailable", error);
                safe->refreshChannelInserts();
            }
            else if (selected == 2) safe->chooseChannelInsert (channel, slot);]=])
file(WRITE "${SC220_APP_GENERATED_SOURCE}" "${_app}")
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P23: versioned six-slot session and pre-callback Signature restore")

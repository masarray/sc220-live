# Script-mode QA does not evaluate CMakeLists.txt options, so the free
# public edition must retain the same default during generator-only checks.
if(NOT DEFINED SC220_LIVE_PUBLIC_FREE)
    set(SC220_LIVE_PUBLIC_FREE ON)
endif()

# P6E hardware/licensing polish.
#
# 1) Make the Windows tray icon deterministic even when Explorer is still
#    settling at process startup: render the canonical SC220 favicon to a 32px
#    ARGB surface and re-apply it a few times. Never fall back to ASK-P artwork.
# 2) Public host has no trial or payment gate.

if(NOT DEFINED SC220_APP_GENERATED_SOURCE
   OR NOT DEFINED SC220_UI_MONITOR_GENERATED_SOURCE)
    message(FATAL_ERROR "SC220 P6E requires generated application and UI sources")
endif()

file(READ "${SC220_APP_GENERATED_SOURCE}" _app)
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)

function(sc220_p6e_once variable_name label anchor replacement)
    set(_value "${${variable_name}}")
    string(FIND "${_value}" "${anchor}" _position)
    if(_position EQUAL -1)
        message(FATAL_ERROR "SC220 P6E anchor changed: ${label}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" _value "${_value}")
    set(${variable_name} "${_value}" PARENT_SCOPE)
endfunction()

# ---------------------------------------------------------------------------
# Windows system-tray reliability
# ---------------------------------------------------------------------------
sc220_p6e_once(_app "tray startup retry timer"
    "class TrayIcon final : public juce::SystemTrayIconComponent"
    "class TrayIcon final : public juce::SystemTrayIconComponent, private juce::Timer")

sc220_p6e_once(_app "deterministic canonical tray install"
[=[
        int iconBytes = 0;
        const char* iconData = BinaryData::getNamedResource ("favicon_96x96_png", iconBytes);
        if (iconData == nullptr || iconBytes <= 0)
            iconData = BinaryData::getNamedResource ("favicon_512x512_png", iconBytes);
        if (iconData != nullptr && iconBytes > 0)
        {
            const auto icon = juce::ImageCache::getFromMemory (iconData, iconBytes);
            if (icon.isValid())
                setIconImage (icon, icon);
        }
        setIconTooltip ("SC220 Live - running in background");
]=]
[=[
        installTrayIcon();
        // Explorer may still be rebuilding the notification area during login
        // or after an explorer.exe restart. Re-applying a small native-sized
        // image is cheap and prevents a valid long-lived tray object from
        // remaining icon-less because its first shell registration lost a race.
        startTimer (1200);
]=])

sc220_p6e_once(_app "tray private runtime"
[=[
private:
    LiveAudioEngine& audioEngine;
    std::function<void()> showMainWindow;
    std::function<void()> showMiniController;
    std::function<void()> quitApplication;
};
]=]
[=[
private:
    void timerCallback() override
    {
        installTrayIcon();
        if (++trayRefreshPass >= 3)
            stopTimer();
    }

    void installTrayIcon()
    {
        int iconBytes = 0;
        const char* iconData = BinaryData::getNamedResource ("favicon_96x96_png", iconBytes);
        if (iconData == nullptr || iconBytes <= 0)
            iconData = BinaryData::getNamedResource ("favicon_512x512_png", iconBytes);

        juce::Image source;
        if (iconData != nullptr && iconBytes > 0)
            source = juce::ImageCache::getFromMemory (iconData, iconBytes);

        trayImage = juce::Image (juce::Image::ARGB, 32, 32, true);
        juce::Graphics iconGraphics (trayImage);
        if (source.isValid())
        {
            iconGraphics.drawImageWithin (source, 1, 1, 30, 30,
                                          juce::RectanglePlacement::centred, false);
        }
        else
        {
            // Brand-safe emergency fallback. This is deliberately SC220-only;
            // the removed ASK-P/VST icon can never reappear in the tray.
            iconGraphics.setColour (juce::Colour (0xff0d1922));
            iconGraphics.fillRoundedRectangle ({ 1.0f, 1.0f, 30.0f, 30.0f }, 7.0f);
            iconGraphics.setColour (juce::Colour (0xff13bfe8));
            iconGraphics.drawEllipse ({ 6.0f, 6.0f, 20.0f, 20.0f }, 2.0f);
            iconGraphics.setColour (juce::Colours::white);
            iconGraphics.setFont (juce::FontOptions { 9.0f, juce::Font::bold });
            iconGraphics.drawText ("SC", 5, 7, 22, 18, juce::Justification::centred);
        }

        setIconImage (trayImage, {});
        setIconTooltip ("SC220 Live - running in background");
    }

    LiveAudioEngine& audioEngine;
    std::function<void()> showMainWindow;
    std::function<void()> showMiniController;
    std::function<void()> quitApplication;
    juce::Image trayImage;
    int trayRefreshPass = 0;
};
]=])

# ---------------------------------------------------------------------------
# Free-only tray reliability. Paid UI is removed by P12.
# Do not compile payment, activation, or hardware entitlement gates.
file(WRITE "${SC220_APP_GENERATED_SOURCE}" "${_app}")
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P6E: reliable native tray, no paid runtime")

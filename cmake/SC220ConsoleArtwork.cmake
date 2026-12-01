# Final presentation boundary on P25. Older generators keep their original
# guards and layout anchors; only the final UI translation unit is affected.
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)
string(PREPEND _ui "#include \"SC220ConsoleArtwork.h\"\n#include \"SC220ButtonArtwork.h\"\n")

# Preserve the P11 state properties, native Button input and existing fonts;
# replace the old visual background/text only after earlier guards run.
sc220_p5_range(_ui "approved V2 tactile button surface"
[=[    void drawButtonBackground (juce::Graphics& g, juce::Button& button,]=]
[=[    void drawComboBox (juce::Graphics& g, int width, int height, bool,]=]
[=[    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour&, bool highlighted, bool down) override
    {
        sc220::buttonArt::draw (g, button.getLocalBounds().toFloat(),
                                sc220::buttonArt::styleFor (button, highlighted, down));
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool highlighted, bool down) override
    {
        const auto s = sc220::buttonArt::styleFor (button, highlighted, down);
        const bool smallFx = static_cast<bool> (button.getProperties()["sc220FxPower"])
                          || static_cast<bool> (button.getProperties()["sc220FxMenu"]);
        const auto font = s.fxSlot ? interMediumFont (11.0f)
                        : smallFx ? interFont (10.0f)
                                  : getTextButtonFont (button, button.getHeight());
        sc220::buttonArt::drawText (g, button, font, s);
    }

]=])

# The established P5 helper replaces a unique method range. Keep the native
# slider radius and non-vertical fallback; no changes to mouse or value law.
sc220_p5_range(_ui "Graphite Ice native rotary renderer"
[=[    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,]=]
[=[    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,]=]
[=[    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float position, float startAngle, float endAngle,
                           juce::Slider& slider) override
    {
        sc220::console::drawRotary (g, x, y, width, height, position, startAngle,
                                   endAngle, slider.isEnabled());
    }

]=])

sc220_p5_range(_ui "complete calibrated vector fader renderer"
[=[    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,]=]
[=[    int getSliderThumbRadius (juce::Slider& slider) override]=]
[=[    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                    minSliderPos, maxSliderPos, style, slider);
            return;
        }
        const float alpha = slider.isEnabled() ? 1.0f : 0.36f;
        const float centreX = sc220::fader::railCentre (static_cast<float> (x),
                                                       static_cast<float> (width));
        sc220::fader::drawTrackAndScale (g, slider, centreX, static_cast<float> (x),
            static_cast<float> (y), static_cast<float> (width), static_cast<float> (height),
            alpha, interFont (9.0f));
        const auto cap = sc220::fader::capBounds (centreX, sliderPos,
            static_cast<float> (width), static_cast<float> (height));
        sc220::fader::draw (g, slider, cap, alpha);
    }

]=])

sc220_p5_once(_ui "explicit channel role"
[=[    configureFader (streamFader);]=]
[=[    configureFader (streamFader);
    sc220::fader::setRole (sc220Fader, sc220::fader::Role::mic);
    sc220::fader::setRole (sc220MonoLeftFader, sc220::fader::Role::mic);
    sc220::fader::setRole (sc220MonoRightFader, sc220::fader::Role::mic);
    sc220::fader::setRole (pcFader, sc220::fader::Role::music);
    sc220::fader::setRole (streamFader, sc220::fader::Role::master);]=])

# Final console presentation uses one source file for geometry and passive
# paint. Earlier legacy layout guards are consumed before this boundary.
file(READ "${CMAKE_CURRENT_LIST_DIR}/../live/SC220ConsoleLayout.inc" _console_layout)
string(FIND "${_console_layout}" "// SC220_LAYOUT_RESIZE" _layout_split)
if(_layout_split LESS 0)
  message(FATAL_ERROR "SC220 layout split missing")
endif()
string(SUBSTRING "${_console_layout}" 0 ${_layout_split} _console_paint)
string(SUBSTRING "${_console_layout}" ${_layout_split} -1 _console_resize)
sc220_p5_range(_ui "complete console surface"
[=[void SC220MainComponent::drawInputSurface (juce::Graphics& g)]=]
[=[void SC220MainComponent::drawFooter (juce::Graphics& g)]=]
"${_console_paint}")
# Refuse to overwrite any non-layout methods that a later generator adds.
string(FIND "${_ui}" "void SC220MainComponent::resized()" _resize_begin)
string(SUBSTRING "${_ui}" ${_resize_begin} -1 _resize_tail)
string(REGEX MATCHALL "void SC220MainComponent::" _resize_methods "${_resize_tail}")
list(LENGTH _resize_methods _resize_count)
if(NOT _resize_count EQUAL 1)
    message(FATAL_ERROR "Unexpected methods after resized; preserve them explicitly")
endif()
sc220_p5_range(_ui "complete responsive console layout"
[=[void SC220MainComponent::resized()]=]
[=[} // namespace askp::live]=]
"${_console_resize}\n")
foreach(required IN ITEMS
    "sc220::console::drawRotary" "sc220::fader::drawTrackAndScale"
    "sc220::fader::setRole (sc220MonoLeftFader, sc220::fader::Role::mic)"
    "sc220::fader::setRole (sc220MonoRightFader, sc220::fader::Role::mic)"
    "sc220::fader::setRole (pcFader, sc220::fader::Role::music)"
    "sc220::fader::setRole (streamFader, sc220::fader::Role::master)"
    "channelInsertPowers" "channelInsertMenus" "channelRackAreas"
    "showChannelInsertEditor (channel, slot)" "chooseChannelInsert (channel, slot)")
  string(FIND "${_ui}" "${required}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "P25 console surface contract missing: ${required}")
  endif()
endforeach()
string(FIND "${_ui}" "drawFaderScale (g," old_scale)
if(NOT old_scale EQUAL -1)
    message(FATAL_ERROR "Duplicate parent scale remains")
endif()
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P25 console: straight colored caps, native calibrated rail, Graphite Ice rotary, six FX intact")

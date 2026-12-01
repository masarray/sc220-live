# Final presentation boundary on P25. Older generators keep their original
# guards and layout anchors; only the final UI translation unit is affected.
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)
string(PREPEND _ui "#include \"SC220ConsoleArtwork.h\"\n")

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

# P13 parent scale is now superseded by the child's value-mapped scale.
sc220_p5_once(_ui "remove duplicate input scale"
[=[    if (audioEngine.getInputChannelMode() == 2)
        drawFaderScale (g, sc220Fader.getBounds());
    drawFaderScale (g, pcFader.getBounds());]=] "")
sc220_p5_once(_ui "remove duplicate master scale"
[=[    drawFaderScale (g, streamFader.getBounds());]=] "")

# Presentation-only chassis/FX cosmetics. Controls, IDs, text/state,
# positions, callbacks and native VST editor lifecycle remain unchanged.
sc220_p5_once(_ui "channel identity marks"
[=[        g.setColour (channel == 0 ? palette::cyan : palette::amber);]=]
[=[        g.setColour (channel == 0 ? juce::Colour (0xffe3e5e3)
                                  : juce::Colour (0xff579bd1));]=])
sc220_p5_once(_ui "directional satin channel surface"
[=[        juce::ColourGradient chassis (palette::surfaceAlt, plate.getX(), plate.getY(),
                                       palette::surface, plate.getRight(), plate.getBottom(), false);
        chassis.addColour (0.56, palette::surfaceAlt.darker (0.035f));]=]
[=[        juce::ColourGradient chassis (juce::Colour (0xff252d34), plate.getCentreX(), plate.getY(),
                                       palette::surface, plate.getCentreX(), plate.getBottom(), false);
        chassis.addColour (0.28, juce::Colour (0xff1d252d));
        chassis.addColour (0.78, juce::Colour (0xff181f25));]=])
sc220_p5_once(_ui "recessed FX chassis"
[=[        g.setColour (palette::screen.withAlpha (0.86f));
        g.fillRoundedRectangle (plate, 4.0f);]=]
[=[        g.setColour (juce::Colour (0xff080d10));
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (juce::Colour (0xff202a31));
        g.drawHorizontalLine (rack.getBottom() - 1, plate.getX() + 4.0f,
                              plate.getRight() - 4.0f);]=])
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

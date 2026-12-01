# Final presentation boundary on P25. Older generators keep their original
# guards and layout anchors; only the final UI translation unit is affected.
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" _ui)
string(PREPEND _ui "#include \"SC220ConsoleArtwork.h\"\n#include \"SC220ButtonArtwork.h\"\n#include \"SC220ConsoleGeometry.h\"\n#include \"SC220MeterArtwork.h\"\n")

# Replace the fixed 34px inset with the exact same geometry used by artwork
# and the standalone JUCE test. No change to value law or drag semantics.
sc220_p5_once(_ui "calibrated fader travel inset"
[=[        if (slider.getSliderStyle() == juce::Slider::LinearVertical)
            return 34;]=]
[=[        if (slider.getSliderStyle() == juce::Slider::LinearVertical)
            return sc220::fader::thumbRadius (slider);]=])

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

# Keep both selected and placeholder text legible, including when JUCE
# updates its internal Label after a new selection or a colour change.
sc220_p5_once(_ui "neutral high-contrast combo text"
[=[setColour (juce::ComboBox::textColourId, palette::cyan);]=]
[=[setColour (juce::ComboBox::textColourId, juce::Colour (0xffd5dfe5));]=])
# Quiet selectors: contrast and arrow define the control; no normal gray outline.
sc220_p5_range(_ui "quiet selector surface"
[=[    void drawComboBox (juce::Graphics& g, int width, int height, bool,]=]
[=[    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,]=]
[=[    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override
    {
        const auto area = box.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colour (0xff11191e));
        g.fillRoundedRectangle (area, 3.0f);
        if (box.hasKeyboardFocus (true) || box.isMouseOverOrDragging())
        {
            g.setColour (palette::cyan.withAlpha (0.65f));
            g.drawRoundedRectangle (area, 3.0f, 0.8f);
        }
        const float cx = float (width)-11.0f, cy = float (height)*0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (cx-3.5f,cy-2.0f);
        arrow.lineTo (cx,cy+2.0f);
        arrow.lineTo (cx+3.5f,cy-2.0f);
        g.setColour (palette::ink.withAlpha (box.isEnabled()?0.9f:0.35f));
        g.strokePath (arrow,juce::PathStrokeType (1.4f));
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6,1,juce::jmax(1,box.getWidth()-25),juce::jmax(1,box.getHeight()-2));
        label.setFont (interMediumFont (11.5f));
        label.setColour (juce::Label::textColourId, juce::Colour (0xffd5dfe5));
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
        // Vertical faders have no text box. JUCE gives us an inset travel
        // rectangle, not the complete component. Use actual native value
        // coordinates but size and clip artwork against the whole surface.
        const auto surface = slider.getLocalBounds().toFloat();
        sc220::fader::drawTrackAndScale (g, slider, centreX, surface.getX(),
            surface.getY(), surface.getWidth(), surface.getHeight(),
            alpha, interFont (9.0f));
        const auto cap = sc220::fader::capBounds (centreX, sliderPos,
            surface.getWidth(), surface.getHeight());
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
[=[void SC220MainComponent::drawHeader (juce::Graphics& g)]=]
[=[void SC220MainComponent::resized()]=]
"${_console_paint}")
# Replace only the view of loudness; retain P3/P22 telemetry authority.
sc220_p5_range(_ui "compact numeric programme loudness"
[=[class SC220MainComponent::LoudnessDisplay final : public juce::Component]=]
[=[SC220MainComponent::SC220MainComponent]=]
[=[class SC220MainComponent::LoudnessDisplay final : public juce::Component
{
public:
    void setReading (float nextIntegrated, float nextMomentary, float nextTruePeak,
                     float nextElapsedSeconds, bool nextReady)
    {
        integratedLufs = nextIntegrated;
        momentaryLufs = nextMomentary;
        truePeak = nextTruePeak;
        elapsedSeconds = nextElapsedSeconds;
        ready = nextReady;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().reduced (6,3);
        const bool programmeActive = std::isfinite (momentaryLufs) && momentaryLufs > -70.0f;
        const auto number = [] (float v) { return std::isfinite (v) && v > -100.0f
            ? juce::String (v,1) : juce::String ("--"); };
        g.setColour (palette::muted);
        g.setFont (interFont (9.0f,true));
        g.drawFittedText ("PROGRAM LOUDNESS", area.withHeight (15),juce::Justification::centredLeft,1);
        const auto left = area.withWidth (area.getWidth()*53/100);
        const auto right = area.withTrimmedLeft (left.getWidth());
        g.setColour (palette::ink);
        g.setFont (interFont (26.0f,true));
        g.drawFittedText (programmeActive ? number (momentaryLufs) : juce::String ("--"),
                          left.withY (area.getY()+16).withHeight (32),juce::Justification::centredLeft,1);
        g.setColour (palette::muted);
        g.setFont (interFont (10.0f));
        g.drawFittedText ("LUFS-M",left.withY (area.getY()+48).withHeight (14),juce::Justification::centredLeft,1);
        g.drawFittedText (number (integratedLufs)+" LUFS-I",right.withY(area.getY()+20).withHeight(18),
                          juce::Justification::centredLeft,1);
        g.setColour (truePeak > -1.0f ? palette::amber : palette::ink);
        g.drawFittedText (number (truePeak)+" dBTP",right.withY(area.getY()+40).withHeight(18),
                          juce::Justification::centredLeft,1);
        if (! programmeActive)
        {
            g.setColour (palette::muted);
            g.setFont (interFont (8.5f));
            g.drawFittedText (elapsedSeconds < 0.4f && !ready ? "CALIBRATING" : "PROGRAM SILENCE",
                area.withY(area.getBottom()-19).withHeight(12),juce::Justification::centredLeft,1);
        }
        const float level = programmeActive ? juce::jlimit(0.0f,1.0f,(momentaryLufs+36.0f)/30.0f) : 0.0f;
        const float step = float(area.getWidth())/24.0f;
        for (int i=0;i<24;++i)
        {
            const auto colour = i>=20 ? palette::red : i>=15 ? palette::amber : palette::green;
            g.setColour (colour.withAlpha (programmeActive && float(i)/24.0f < level ? 0.92f : 0.16f));
            g.fillRect (float(area.getX())+i*step,float(area.getBottom()-5),step-2.0f,5.0f);
        }
    }
private:
    float integratedLufs=-120.0f, momentaryLufs=-120.0f, truePeak=-120.0f, elapsedSeconds=0.0f;
    bool ready=false;
};

]=])
# Startup uses the same compact minimum as the actual layout; larger windows
# stay supported. No application lifecycle changes.
file(READ "${SC220_APP_GENERATED_SOURCE}" _compact_app)
sc220_p5_once(_compact_app "compact console minimum" "setResizeLimits (1080, 680, 1760, 1080)" "setResizeLimits (960, 540, 1760, 1080)")
sc220_p5_once(_compact_app "compact console startup" "centreWithSize (1280, 720)" "centreWithSize (960, 540)")
file(WRITE "${SC220_APP_GENERATED_SOURCE}" "${_compact_app}")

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
# Remove only the analyzer chassis outline, not scale ticks or focus cues.
string(FIND "${_ui}" "class SC220MainComponent::LiveSpectrumDisplay" _spectrum_begin)
string(FIND "${_ui}" "class SC220MainComponent::LoudnessDisplay" _spectrum_end)
if(_spectrum_begin LESS 0 OR _spectrum_end LESS _spectrum_begin)
    message(FATAL_ERROR "Spectrum boundary missing")
endif()
math(EXPR _spectrum_len "${_spectrum_end}-${_spectrum_begin}")
string(SUBSTRING "${_ui}" ${_spectrum_begin} ${_spectrum_len} _spectrum)
string(REGEX REPLACE "        g[.]drawRoundedRectangle [(]area,[^\n]*[\n]" "" _quiet_spectrum "${_spectrum}")
# Responsive graph margins and segment gaps; keep the same telemetry and
# 14-band frequency labels. The former 34px side padding wasted 24% of
# the compact plot width and fixed 1.7px gaps nearly erased short segments.
sc220_p5_once(_quiet_spectrum "compact analyzer plot"
[=[auto graph = area.reduced (34.0f, 26.0f);
        graph.removeFromBottom (15.0f);]=]
[=[auto graph = area.reduced (14.0f, 23.0f);
        graph.removeFromBottom (5.0f);]=])
sc220_p5_once(_quiet_spectrum "adaptive segment gap"
[=[constexpr float segmentGap = 1.7f;]=]
[=[const float segmentGap = juce::jlimit (0.8f, 1.7f, graph.getHeight() / 100.0f);]=])
sc220_p5_once(_quiet_spectrum "analyzer heading margin"
[=[area.getX() + 34.0f]=]
[=[area.getX() + 14.0f]=])
sc220_p5_once(_quiet_spectrum "analyzer status alignment"
[=[area.getRight() - 170.0f]=]
[=[area.getRight() - 150.0f]=])
string(REPLACE "${_spectrum}" "${_quiet_spectrum}" _ui "${_ui}")
# Shared GUI peak-hold envelope; audio telemetry authority remains unchanged.
# Single shared renderer for production and native GUI-only tests.
string(FIND "${_ui}" "class SC220MainComponent::StereoMeter" _meter_start)
string(FIND "${_ui}" "class SC220MainComponent::LiveSpectrumDisplay" _meter_end)
if(_meter_start LESS 0 OR _meter_end LESS _meter_start)
    message(FATAL_ERROR "Stereo meter renderer boundary missing")
endif()
math(EXPR _meter_len "${_meter_end}-${_meter_start}")
string(SUBSTRING "${_ui}" ${_meter_start} ${_meter_len} _meter)
set(_portrait_meter "${_meter}")
sc220_p5_once(_portrait_meter "independent GUI stereo peak hold"
[=[        right = rightDb;
        repaint();]=]
[=[        right = rightDb;
        const auto now = juce::Time::getMillisecondCounterHiRes();
        peakLeft.update (leftDb, now);
        peakRight.update (rightDb, now);
        repaint();]=])
sc220_p5_range(_portrait_meter "shared portrait stereo LED renderer"
[=[    void paint (juce::Graphics& g) override]=]
[=[    float left = -120.0f;]=]
[=[    void paint (juce::Graphics& g) override
    {
        sc220::meter::draw (g, getLocalBounds(), left, right,
                            interFont (8.0f, true), palette::muted,
                            palette::green, palette::amber, palette::red,
                            peakLeft.value(), peakRight.value());
    }

private:
    sc220::meter::PeakHold peakLeft, peakRight;
]=])
string(REPLACE "${_meter}" "${_portrait_meter}" _ui "${_ui}")
file(WRITE "${SC220_UI_MONITOR_GENERATED_SOURCE}" "${_ui}")
message(STATUS "SC220 P25 console: straight colored caps, native calibrated rail, Graphite Ice rotary, six FX intact")

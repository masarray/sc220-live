#include "SC220FaderArtwork.h"
#include <iostream>

namespace {
struct PreviewLookAndFeel : juce::LookAndFeel_V4
{
    int getSliderThumbRadius (juce::Slider&) override { return 34; }
};

void setup (juce::Slider& slider, PreviewLookAndFeel& lf, int width, int height)
{
    slider.setLookAndFeel (&lf);
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (-60.0, 12.0, 0.1);
    slider.setBounds (0, 0, width, height);
}

void previousSurface (juce::Graphics& g, juce::Slider& slider, float pos)
{
    const float w = static_cast<float> (slider.getWidth());
    const float h = static_cast<float> (slider.getHeight());
    const float cx = w * 0.5f;
    const juce::Rectangle<float> track (cx - 5.0f, 12.0f, 10.0f, h - 24.0f);
    g.setColour (juce::Colours::black.withAlpha (0.16f));
    g.fillRoundedRectangle (track.expanded (2.0f, 1.0f), 4.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050606), track.getX(), track.getY(),
        juce::Colour (0xff242625), track.getRight(), track.getY(), false));
    g.fillRoundedRectangle (track, 3.6f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawVerticalLine (juce::roundToInt (cx), track.getY() + 3.0f, track.getBottom() - 3.0f);
    g.setFont (juce::Font (juce::FontOptions (9.5f)));
    for (int db : { 12, 6, 0, -6, -18, -30, -42, -60 })
    {
        const float y = 18.0f + (12.0f - static_cast<float> (db)) / 72.0f * (h - 36.0f);
        const bool major = db == 0 || db == -60;
        g.setColour (juce::Colour (db == 0 ? 0xffedf3f6 : 0xff84919a).withAlpha (major ? 0.88f : 0.66f));
        g.drawLine (cx + 9.0f, y, cx + (major ? 17.0f : 14.0f), y, major ? 1.0f : 0.7f);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::roundToInt (cx + 20.0f),
                    juce::roundToInt (y - 7.0f), 28, 14, juce::Justification::centredLeft);
    }
    constexpr float s = 65.5f / 132.2f;
    sc220::fader::draw (g, slider, { cx - 20.0f + 2.1f * s, pos - 32.75f + 2.3f * s, 40.0f, 65.5f }, 1.0f);
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    using namespace sc220::fader;
    PreviewLookAndFeel lf;
    const Role roles[] { Role::mic, Role::music, Role::master };
    const char* labels[] { "MIC / SC220", "MUSIC / PC AUDIO", "MASTER / STREAM" };
    if (! artwork (Role::mic) || ! artwork (Role::music) || ! artwork (Role::master)) return 1;
    if (artwork (Role::mic) != artwork (Role::mic)) return 2;
    // Verify actual native value positions and full painted thumb at all travel limits.
    for (int w : { 46, 60, 68 })
        for (int h : { 158, 190, 240 })
        {
            juce::Slider slider;
            setup (slider, lf, w, h);
            const auto x = railCentre (0.0f, static_cast<float> (w));
            const auto high = slider.getPositionOfValue (12.0);
            const auto low = slider.getPositionOfValue (-60.0);
            if (!(high < slider.getPositionOfValue (0.0) && slider.getPositionOfValue (0.0) < low))
                return 3;
            for (float pos : { high, low })
            {
                const auto cap = capBounds (x, pos, static_cast<float> (w), static_cast<float> (h));
                if (cap.getX() < 0.0f || cap.getRight() > w || cap.getY() < 0.0f || cap.getBottom() > h)
                    return 4;
            }
            slider.setLookAndFeel (nullptr);
        }

    constexpr int width = 560, height = 570;
    juce::Image image (juce::Image::RGB, width * 2, height * 2, true);
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    g.fillAll (juce::Colour (0xff10151a));
    for (int row = 0; row < 2; ++row)
    {
        g.setColour (juce::Colour (0xffedf3f6));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (row == 0 ? "BEFORE: THUMB ONLY" : "AFTER: FULL FADER", 12, row * 285, 530, 20,
                    juce::Justification::centredLeft);
        for (int col = 0; col < 3; ++col)
        {
            const int x = 12 + col * 181, y = row * 285 + 24;
            g.setColour (juce::Colour (0xff151b21));
            g.fillRoundedRectangle (static_cast<float> (x), static_cast<float> (y), 172.0f, 254.0f, 4.0f);
            g.setColour (juce::Colour (0xffedf3f6));
            g.setFont (juce::Font (juce::FontOptions (11.0f)));
            g.drawText (labels[col], x, y + 4, 172, 16, juce::Justification::centred);
            juce::Slider slider;
            setup (slider, lf, 60, 224);
            setRole (slider, roles[col]);
            if (getRole (slider) != roles[col]) return 5;
            const double values[] { -6.0, -18.0, 0.0 };
            slider.setValue (values[col], juce::dontSendNotification);
            const float pos = slider.getPositionOfValue (values[col]);
            {
                const juce::Graphics::ScopedSaveState state (g);
                g.addTransform (juce::AffineTransform::translation (static_cast<float> (x + 52),
                                                                   static_cast<float> (y + 23)));
                if (row == 0) previousSurface (g, slider, pos);
                else
                {
                    const float cx = railCentre (0.0f, 60.0f);
                    drawTrackAndScale (g, slider, cx, 0.0f, 0.0f, 60.0f, 224.0f, 1.0f,
                                       juce::Font (juce::FontOptions (9.0f)));
                    draw (g, slider, capBounds (cx, pos, 60.0f, 224.0f), 1.0f);
                }
            }
            slider.setLookAndFeel (nullptr);
        }
    }
    const auto output = juce::File::getCurrentWorkingDirectory().getChildFile (
        argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("fader-before-after.png"));
    if (output.existsAsFile() && !output.deleteFile()) return 6;
    juce::FileOutputStream stream (output);
    if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream (image, stream)) return 7;
    std::cout << output.getFullPathName() << "\n";
    return 0;
}

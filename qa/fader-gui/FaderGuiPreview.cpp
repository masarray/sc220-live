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

const juce::Drawable* beforeArtwork (sc220::fader::Role role)
{
    using sc220::fader::Role;
    static const auto mic = juce::Drawable::createFromImageData (
        BinaryData::preview_before_mic_svg, BinaryData::preview_before_mic_svgSize);
    static const auto music = juce::Drawable::createFromImageData (
        BinaryData::preview_before_music_svg, BinaryData::preview_before_music_svgSize);
    static const auto master = juce::Drawable::createFromImageData (
        BinaryData::preview_before_master_svg, BinaryData::preview_before_master_svgSize);
    return role == Role::mic ? mic.get() : role == Role::music ? music.get() : master.get();
}

void previousSurface (juce::Graphics& g, juce::Slider& slider, float pos)
{
    using namespace sc220::fader;
    const auto w = static_cast<float> (slider.getWidth());
    const auto h = static_cast<float> (slider.getHeight());
    const auto cx = railCentre (0.0f, w);
    drawTrackAndScale (g, slider, cx, 0.0f, 0.0f, w, h, 1.0f,
                       juce::Font (juce::FontOptions (9.0f)));
    const float capH = juce::jmin (65.5f, w * 0.88f, h * 0.31f);
    const float s = capH / 132.2f, capW = 64.8f * s;
    if (const auto* before = beforeArtwork (getRole (slider)))
        before->drawWithin (g, { cx - capW * 0.5f + 2.1f * s,
                                pos - capH * 0.5f + 2.3f * s, capW, capH },
                            juce::RectanglePlacement::centred, 1.0f);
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
    for (const auto role : roles) if (! beforeArtwork (role)) return 8;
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
    // Deterministic CPU-backed image; destroy the graphics context before
    // reading pixels or encoding PNG (avoid deferred native GPU drawing).
    juce::Image image (juce::Image::RGB, width * 2, height * 2, true, juce::SoftwareImageType());
    {
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    g.fillAll (juce::Colour (0xff10151a));
    for (int row = 0; row < 2; ++row)
    {
        g.setColour (juce::Colour (0xffedf3f6));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (row == 0 ? "BEFORE: STRAIGHT BODY" : "AFTER: RAISED SHADOW", 12, row * 285, 530, 20,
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
    }
    // A successful encoder and a non-empty file do not prove a valid render.
    // Reject black/blank/single-colour PNGs using a sparse pixel-content check.
    int dark = 0, light = 0, chromatic = 0;
    for (int y = 0; y < image.getHeight(); y += 4)
        for (int x = 0; x < image.getWidth(); x += 4)
        {
            const auto p = image.getPixelAt (x, y);
            if (p.getBrightness() < 0.18f) ++dark;
            if (p.getBrightness() > 0.60f) ++light;
            if (p.getSaturation() > 0.40f && p.getBrightness() > 0.30f) ++chromatic;
        }
    if (dark < 100 || light < 100 || chromatic < 30)
    {
        std::cerr << "Invalid GUI render content: " << dark << "," << light << "," << chromatic << "\n";
        return 9;
    }
    const auto output = juce::File::getCurrentWorkingDirectory().getChildFile (
        argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("fader-before-after.png"));
    if (output.existsAsFile() && !output.deleteFile()) return 6;
    juce::FileOutputStream stream (output);
    if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream (image, stream)) return 7;
    std::cout << output.getFullPathName() << "\n";
    return 0;
}

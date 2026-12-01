#include "SC220FaderArtwork.h"
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    using namespace sc220::fader;
    auto legacy = juce::Drawable::createFromImageData (
        BinaryData::sc220_fader_thumb_svg, BinaryData::sc220_fader_thumb_svgSize);
    if (legacy == nullptr || artwork (Role::mic) == nullptr
        || artwork (Role::music) == nullptr || artwork (Role::master) == nullptr)
    {
        std::cerr << "SVG decode failed\n";
        return 1;
    }
    const auto* cached = artwork (Role::mic);
    if (cached != artwork (Role::mic))
        return 2;

    // The complete painted silhouette must fit at both native travel limits.
    constexpr float sliderHeight = 240.0f;
    if (capBounds (40.0f, 34.0f).getY() < 0.0f
        || capBounds (40.0f, sliderHeight - 34.0f).getBottom() > sliderHeight)
    {
        std::cerr << "Fader endpoint clipping regression\\n";
        return 6;
    }

    constexpr int width = 600, height = 300;
    juce::Image image (juce::Image::RGB, width * 2, height * 2, true);
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    g.fillAll (juce::Colour (0xff10151a));
    const Role roles[] { Role::mic, Role::music, Role::master };
    const char* labels[] { "MIC / SC220", "MUSIC / PC AUDIO", "MASTER / STREAM" };
    for (int row = 0; row < 2; ++row)
    {
        g.setColour (juce::Colour (0xffedf3f6));
        g.setFont (14.0f);
        g.drawText (row == 0 ? "BEFORE" : "AFTER", 12, row * 150, 88, 150,
                    juce::Justification::centredLeft);
        for (int col = 0; col < 3; ++col)
        {
            const int x = 106 + col * 161, y = row * 150 + 8;
            const float cx = static_cast<float> (x + 77), pos = static_cast<float> (y + 75);
            g.setColour (juce::Colour (0xff151b21));
            g.fillRoundedRectangle (static_cast<float> (x), static_cast<float> (y), 152.0f, 132.0f, 5.0f);
            g.setColour (juce::Colour (0xffedf3f6));
            g.setFont (11.0f);
            g.drawText (labels[col], x, y + 4, 152, 14, juce::Justification::centred);
            const juce::Rectangle<float> track (cx - 5.0f, static_cast<float> (y + 24), 10.0f, 100.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050606), track.getX(), track.getY(),
                juce::Colour (0xff242625), track.getRight(), track.getY(), false));
            g.fillRoundedRectangle (track, 3.6f);
            g.setColour (juce::Colour (0xff84919a));
            for (int i = 0; i < 8; ++i)
                g.drawHorizontalLine (y + 26 + i * 13, cx + 9.0f, cx + 17.0f);
            if (row == 0)
                legacy->drawWithin (g, { cx - 16.0f, pos - 34.0f, 40.0f, 68.0f },
                                    juce::RectanglePlacement::centred, 1.0f);
            else
            {
                juce::Slider slider;
                setRole (slider, roles[col]);
                if (getRole (slider) != roles[col]) return 3;
                draw (g, slider, capBounds (cx, pos), 1.0f);
            }
        }
    }
    const auto output = juce::File::getCurrentWorkingDirectory().getChildFile (
        argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("fader-before-after.png"));
    if (output.existsAsFile() && !output.deleteFile()) return 4;
    juce::FileOutputStream stream (output);
    if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream (image, stream)) return 5;
    std::cout << output.getFullPathName() << "\n";
    return 0;
}

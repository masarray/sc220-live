#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace sc220::fader
{
enum class Role { master, mic, music };

inline const juce::Identifier& roleKey()
{
    static const juce::Identifier key ("sc220FaderMaterial");
    return key;
}

inline void setRole (juce::Slider& slider, Role role)
{
    slider.getProperties().set (roleKey(), static_cast<int> (role));
}

inline Role getRole (const juce::Slider& slider)
{
    return static_cast<Role> (static_cast<int> (slider.getProperties().getWithDefault (
        roleKey(), static_cast<int> (Role::master))));
}

// JUCE 8 drawWithin fits the union of drawable bounds, including the shadow.
// SVG body centre (31, 64.5), painted bounds centre (33.1, 66.8), height 132.2.
// Fit a 65.5 px painted height inside the existing 68 px travel envelope,
// shifting right/down to put the BODY/index exactly on the native slider value.
inline constexpr float artworkHeight = 65.5f;
inline constexpr float artworkScale = artworkHeight / 132.2f;
inline constexpr float opticalX = 2.1f * artworkScale;
inline constexpr float opticalY = 2.3f * artworkScale;
inline juce::Rectangle<float> capBounds (float centreX, float sliderPos) noexcept
{
    return { centreX - 20.0f + opticalX, sliderPos - artworkHeight * 0.5f + opticalY,
             40.0f, artworkHeight };
}

inline const juce::Drawable* artwork (Role role)
{
    // Parse once per material on the message thread; no file I/O, filters,
    // bitmap conversion or SVG allocation on subsequent paint calls.
    switch (role)
    {
        case Role::mic:
        {
            static const auto drawable = juce::Drawable::createFromImageData (
                BinaryData::sc220_thumb_mic_svg, BinaryData::sc220_thumb_mic_svgSize);
            return drawable.get();
        }
        case Role::music:
        {
            static const auto drawable = juce::Drawable::createFromImageData (
                BinaryData::sc220_thumb_music_svg, BinaryData::sc220_thumb_music_svgSize);
            return drawable.get();
        }
        default:
        {
            static const auto drawable = juce::Drawable::createFromImageData (
                BinaryData::sc220_thumb_master_svg, BinaryData::sc220_thumb_master_svgSize);
            return drawable.get();
        }
    }
}

inline void draw (juce::Graphics& g, const juce::Slider& slider,
                  juce::Rectangle<float> cap, float alpha)
{
    const auto role = getRole (slider);
    if (const auto* faderThumb = artwork (role))
    {
        faderThumb->drawWithin (g, cap, juce::RectanglePlacement::centred, alpha);
        return;
    }

    // A failed asset must never remove the visible slider or its position mark.
    const auto body = cap.translated (-opticalX, -opticalY).reduced (4.0f, 1.5f);
    g.setColour (juce::Colours::black.withAlpha (0.32f * alpha));
    g.fillRoundedRectangle (body.translated (2.0f, 2.0f), 3.0f);
    const auto colour = role == Role::mic ? juce::Colour (0xff5d7a91)
                      : role == Role::music ? juce::Colour (0xff4c818a)
                                            : juce::Colour (0xff84939d);
    g.setColour (colour.withAlpha (alpha));
    g.fillRoundedRectangle (body, 3.0f);
    g.setColour ((role == Role::master ? juce::Colour (0xff17212a) : juce::Colours::white)
                    .withAlpha (0.9f * alpha));
    g.drawHorizontalLine (juce::roundToInt (body.getCentreY()),
                          body.getX() + 3.0f, body.getRight() - 3.0f);
}
} // namespace sc220::fader

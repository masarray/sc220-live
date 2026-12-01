#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include <cmath>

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

// Full fader visual geometry derived from the approved SVG track/scale:
// track: 15-unit outer body, 12.8-unit inset, 5-stop horizontal gradient;
// scale: bilateral long/short rounded ticks, labels on the right.
// Fit horizontally to the native slider, not to a fixed bitmap or fixed dB grid.
inline float railCentre (float x, float width) noexcept
{
    return x + width * (width < 48.0f ? 0.50f : 0.40f);
}

inline float capHeight (float width, float height) noexcept
{
    return juce::jmin (74.0f, width * 1.30f, height * 0.36f);
}

// JUCE's slider layout subtracts this radius on BOTH ends of travel.
// Size the artwork against the complete component, not the already-inset
// slider region. Reserve enough room for its asymmetric cast shadow.
inline int thumbRadius (const juce::Slider& slider) noexcept
{
    return juce::jmax (1, static_cast<int> (std::ceil (
        capHeight (float (slider.getWidth()), float (slider.getHeight())) * 0.52f)) + 1);
}

// Give the single-channel cap a more substantial molded body while
// preserving the compact dual-mono asset and the native vertical travel.
inline float capWidth (float width, float height) noexcept
{
    return capHeight (width, height) * (67.2f / 132.8f) * (width >= 70.0f ? 1.23f : 1.0f);
}

inline juce::Rectangle<float> capBounds (float centreX, float sliderPos,
                                         float width, float height) noexcept
{
    const float h = capHeight (width, height);
    // Two unfiltered black shadow paths; painted bounds = 67.2 x 132.8.
    // Anchor the actual body/index, not the union of offset shadows.
    const float scale = h / 132.8f;
    const float w = capWidth (width, height);
    return { centreX - w * 0.5f + 3.3f * w / 67.2f,
             sliderPos - h * 0.5f + 2.6f * scale, w, h };
}

inline void drawTrackAndScale (juce::Graphics& g, const juce::Slider& slider,
                               float centreX, float x, float y, float width,
                               float height, float alpha, juce::Font font)
{
    if (width <= 0.0f || height <= 4.0f) return;
    const juce::Graphics::ScopedSaveState state (g);
    const float top = slider.getPositionOfValue (slider.getMaximum());
    const float bottom = slider.getPositionOfValue (slider.getMinimum());
    if (bottom <= top) return;
    const bool compact = width < 48.0f;
    const float s = juce::jmin (width / 120.0f, 0.55f);
    const float outerWidth = juce::jlimit (4.0f, 8.0f, width * 0.135f);
    const float extension = capHeight (width, height) * 0.42f;
    const float railTop = juce::jmax (y + 2.0f, top - extension);
    const float railBottom = juce::jmin (y + height - 2.0f, bottom + extension);
    const juce::Rectangle<float> outer (centreX - outerWidth * 0.5f, railTop,
                                        outerWidth, railBottom - railTop);
    // Same two layers and colors as the approved full-fader SVG.
    g.setColour (juce::Colour (0xff141517).withAlpha (alpha));
    g.fillRoundedRectangle (outer, outerWidth * 0.5f);
    const auto inner = outer.reduced (1.1f * s, 1.1f * s);
    juce::ColourGradient slot (juce::Colour (0xff050606), inner.getX(), inner.getY(),
                               juce::Colour (0xff0d1115), inner.getRight(), inner.getY(), false);
    slot.addColour (0.17, juce::Colour (0xff0d1013));
    slot.addColour (0.55, juce::Colour (0xff1b2228));
    slot.addColour (0.78, juce::Colour (0xff242b31));
    slot.multiplyOpacity (alpha);
    g.setGradientFill (slot);
    g.fillRoundedRectangle (inner, inner.getWidth() * 0.5f);

    // Match actual slider travel/skew, rather than copying the SVG's decorative
    // numbers or guessing the inset. The native slider owns all value mapping.
    const float majorOuter = compact ? width * 0.44f : juce::jmin (18.0f, width * 0.27f);
    const float majorInner = outerWidth * 0.5f + 1.5f;
    const float minorInner = juce::jmax (majorInner, majorOuter - 4.0f);
    const float labelX = centreX + juce::jmax (majorOuter, capWidth (width, height) * 0.55f) + 2.0f;
    const float labelWidth = juce::jmax (0.0f, x + width - labelX);
    const float fontSize = width >= 55.0f ? 10.0f : 8.5f;
    font.setHeight (fontSize);
    g.setFont (font);

    // Greedy label selection prioritizes unity and endpoints. Dense layouts
    // retain ticks but omit overlapping labels. Fixed stack storage, no cache churn.
    constexpr int majorDb[] { 0, 12, -60, -18, -30, -42, 6, -6 };
    float labelPositions[8] {};
    int labelCount = 0;
    const auto tick = [&] (float position, bool major, bool unity)
    {
        const float thickness = major ? (unity ? 1.3f : 1.0f) : 0.65f;
        const float innerEdge = major ? majorInner : minorInner;
        const float length = majorOuter - innerEdge;
        g.setColour (juce::Colour (unity ? 0xffedf3f6 : major ? 0xff9a9a9a : 0xff828282)
                         .withAlpha (alpha * (unity ? 0.95f : major ? 0.62f : 0.35f)));
        g.fillRoundedRectangle (centreX - majorOuter, position - thickness * 0.5f,
                                length, thickness, thickness * 0.5f);
        g.fillRoundedRectangle (centreX + innerEdge, position - thickness * 0.5f,
                                length, thickness, thickness * 0.5f);
    };

    for (const int db : majorDb)
    {
        if (db < slider.getMinimum() || db > slider.getMaximum()) continue;
        const float position = slider.getPositionOfValue (db);
        tick (position, true, db == 0);
        bool fits = ! compact && labelWidth >= 15.0f;
        for (int i = 0; i < labelCount; ++i)
            if (std::abs (position - labelPositions[i]) < fontSize + 3.0f) fits = false;
        if (! fits) continue;
        labelPositions[labelCount++] = position;
        g.setColour (juce::Colour (db == 0 ? 0xffedf3f6 : 0xffb2bac0).withAlpha (alpha));
        g.drawFittedText ((db > 0 ? "+" : "") + juce::String (db),
                          juce::Rectangle<float> (labelX, position - 6.0f, labelWidth, 12.0f)
                              .toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    // Minor subdivisions follow the same dB mapping; avoid subpixel crowding.
    const int step = (bottom - top >= 200.0f) ? 3 : 6;
    for (int db = -60 + step; db < 12; db += step)
    {
        if (db < slider.getMinimum() || db > slider.getMaximum()) continue;
        bool isMajor = false;
        for (const int major : majorDb) if (db == major) isMajor = true;
        if (! isMajor) tick (slider.getPositionOfValue (db), false, false);
    }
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
        faderThumb->drawWithin (g, cap, juce::RectanglePlacement::stretchToFit, alpha);
        return;
    }

    // A failed asset must never remove the visible slider or its position mark.
    const float scale = cap.getHeight() / 132.8f;
    const float sx = cap.getWidth() / 67.2f;
    const auto body = juce::Rectangle<float> (60.6f * sx, 127.6f * scale)
        .withCentre ({ cap.getCentreX() - 3.3f * sx, cap.getCentreY() - 2.6f * scale });
    g.setColour (juce::Colours::black.withAlpha (0.22f * alpha));
    g.fillRoundedRectangle (body.translated (6.6f * sx, 5.2f * scale), 4.5f * scale);
    g.setColour (juce::Colours::black.withAlpha (0.32f * alpha));
    g.fillRoundedRectangle (body.translated (3.1f * sx, 2.4f * scale), 4.5f * scale);
    const auto colour = role == Role::mic ? juce::Colour (0xffc3c7c8)
                      : role == Role::music ? juce::Colour (0xff286dac)
                                            : juce::Colour (0xffad3037);
    g.setColour (colour.withAlpha (alpha));
    g.fillRoundedRectangle (body, 3.0f);
    g.setColour ((role == Role::mic ? juce::Colour (0xff222629) : juce::Colours::white)
                    .withAlpha (0.9f * alpha));
    g.drawHorizontalLine (juce::roundToInt (body.getCentreY()),
                          body.getX() + 3.0f, body.getRight() - 3.0f);
}
} // namespace sc220::fader

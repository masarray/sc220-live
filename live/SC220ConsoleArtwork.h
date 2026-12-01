#pragma once
#include "SC220FaderArtwork.h"

namespace sc220::console
{
// Original vector artwork, inspired by physical lighting and Reverb-SIS's
// separation of body material and parameter indicator. No imported FX code.
inline const juce::Drawable* rotaryArtwork()
{
    static const auto art = juce::Drawable::createFromImageData (
        BinaryData::sc220_knob_graphite_svg, BinaryData::sc220_knob_graphite_svgSize);
    return art.get();
}

inline void drawRotary (juce::Graphics& g, int x, int y, int width, int height,
                        float position, float start, float end, bool enabled)
{
    const auto d = static_cast<float> (juce::jmin (width, height)) - 4.0f;
    if (d < 12.0f) return;
    const auto cx = static_cast<float> (x) + width * 0.5f;
    const auto cy = static_cast<float> (y) + height * 0.5f;
    const auto v = juce::jlimit (0.0f, 1.0f, position);
    const auto alpha = enabled ? 1.0f : 0.38f;
    const auto body = d * 0.82f;
    // Preserve static lighting when the pointer moves. The outer shadow has
    // symmetric painted bounds, so the SVG shares the rotary's actual centre.
    const juce::Rectangle<float> bodyBox (cx - body * 0.5f, cy - body * 0.5f, body, body);
    if (const auto* art = rotaryArtwork())
        art->drawWithin (g, bodyBox, juce::RectanglePlacement::centred, alpha);
    else
    {
        g.setColour (juce::Colour (0xff30373b).withAlpha (alpha));
        g.fillEllipse (bodyBox.reduced (body * 0.12f));
    }
    const int count = d >= 90.0f ? 17 : 11;
    const float ring = d * 0.46f;
    const float w = d >= 90.0f ? 5.0f : 3.4f;
    const float h = d >= 90.0f ? 2.3f : 1.7f;
    for (int i = 0; i < count; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (count - 1);
        const float angle = start + (end - start) * t;
        const float xx = cx + std::sin (angle) * ring;
        const float yy = cy - std::cos (angle) * ring;
        const bool lit = v > 0.0f && t <= v;
        const juce::Graphics::ScopedSaveState scope (g);
        g.addTransform (juce::AffineTransform::rotation (angle).translated (xx, yy));
        const juce::Rectangle<float> led (-w * 0.5f, -h * 0.5f, w, h);
        g.setColour (juce::Colour (0xff080d10).withAlpha (alpha));
        g.fillRoundedRectangle (led.expanded (0.6f), 0.7f);
        g.setColour (juce::Colour (lit ? 0xff65d9eb : 0xff41515a).withAlpha (alpha));
        g.fillRoundedRectangle (led, 0.45f);
    }
    const float a = start + v * (end - start);
    const float px = cx + std::sin (a) * body * 0.24f;
    const float py = cy - std::cos (a) * body * 0.24f;
    const float r = juce::jmax (1.7f, d * 0.028f);
    const juce::Rectangle<float> dot (px - r, py - r, 2.0f * r, 2.0f * r);
    g.setColour (juce::Colour (0xff10191e).withAlpha (alpha));
    g.fillEllipse (dot.expanded (1.0f));
    g.setColour (juce::Colour (0xffb7f5fd).withAlpha (alpha));
    g.fillEllipse (dot);
}
} // namespace sc220::console

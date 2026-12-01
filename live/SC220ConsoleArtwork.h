#pragma once
#include "SC220FaderArtwork.h"
#include "ReverbSisGraphiteSkin.h"

namespace sc220::console
{
namespace reverb = armix::builtin_fx::reverb_ui::graphite;

// Header illustration is device identity, not hardware meter telemetry.
// Shared with GUI-only qualification, so state and aspect-fit are tested
// without opening any audio device.
inline void drawDeviceIdentity (juce::Graphics& g, const juce::Image& image,
                                juce::Rectangle<int> bounds, bool connected)
{
    if (! image.isValid() || bounds.isEmpty()) return;
    const juce::Graphics::ScopedSaveState save (g);
    g.setOpacity (connected ? 1.0f : 0.32f);
    g.drawImageWithin (image, bounds.getX(), bounds.getY(), bounds.getWidth(),
                       bounds.getHeight(), juce::RectanglePlacement::centred, false);
}


inline const juce::Image& rotaryArtwork()
{
    return reverb::knobArtwork();
}

// Scale the COMPLETE Reverb-SIS dial as a unit. Do not reinterpret its
// profile, lighting, knurl, shadow, LED geometry, or luminous pointer.
inline bool useHero (int width, int height) noexcept
{
    return juce::jmin (width, height) >= 150;
}
inline float rotaryExtent (bool hero) noexcept
{
    const reverb::DialGeometry d { hero };
    // Include the full shadow as well as the LED seats and their halos.
    return juce::jmax (d.extent() + 2.0f,
        float (reverb::radius) * d.scale() * 1.08f + 2.0f);
}
inline float rotaryScale (int width, int height, bool hero) noexcept
{
    return juce::jmax (0.0f, float (juce::jmin (width, height)) - 4.0f)
        / (2.0f * rotaryExtent (hero));
}

inline void drawRotary (juce::Graphics& g, int x, int y, int width, int height,
                        float position, float start, float end, bool enabled)
{
    if (juce::jmin (width, height) < 16) return;
    const bool hero = useHero (width, height);
    const float scale = rotaryScale (width, height, hero);
    const juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (scale).translated (
        float (x) + float (width) * 0.5f, float (y) + float (height) * 0.5f));
    if (! enabled) g.beginTransparencyLayer (0.38f);
    reverb::drawKnob (g, 0.0f, 0.0f, hero, position, start, end);
    if (! enabled) g.endTransparencyLayer();
}
} // namespace sc220::console

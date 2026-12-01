#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include <array>
#include <memory>
#include <cmath>

namespace sc220::buttonArt
{
enum class State { normal, active, pressed, disabled };
struct Bytes { const void* data; int size; };
inline Bytes bytes (bool ivory, State state)
{
    using namespace BinaryData;
    const Bytes graphite[] {
        { sc220_button_graphite_normal_svg, sc220_button_graphite_normal_svgSize },
        { sc220_button_graphite_active_svg, sc220_button_graphite_active_svgSize },
        { sc220_button_graphite_pressed_svg, sc220_button_graphite_pressed_svgSize },
        { sc220_button_graphite_disabled_svg, sc220_button_graphite_disabled_svgSize }
    };
    const Bytes light[] {
        { sc220_button_ivory_normal_svg, sc220_button_ivory_normal_svgSize },
        { sc220_button_ivory_active_svg, sc220_button_ivory_active_svgSize },
        { sc220_button_ivory_pressed_svg, sc220_button_ivory_pressed_svgSize },
        { sc220_button_ivory_disabled_svg, sc220_button_ivory_disabled_svgSize }
    };
    return (ivory ? light : graphite)[static_cast<int> (state)];
}

// Adapt only the width of the approved vector paths. Corner radius, bevel,
// depth and the vertical gradient remain proportional to button height.
inline void adapt (juce::XmlElement& xml, int width)
{
    const double delta = width - 80.0;
    xml.setAttribute ("width", width);
    xml.setAttribute ("viewBox", "0 0 " + juce::String (width) + " 28");
    const auto walk = [delta] (auto&& self, juce::XmlElement& element) -> void
    {
        if (element.hasTagName ("rect") && element.hasAttribute ("width"))
            element.setAttribute ("width", element.getDoubleAttribute ("width") + delta);
        if (element.hasTagName ("path"))
            element.setAttribute ("d", element.getStringAttribute ("d").replace (
                "H73.600", "H" + juce::String (73.6 + delta, 3)));
        // Status is painted separately so a pressed key never loses its lamp.
        for (auto* child = element.getFirstChildElement(); child != nullptr;)
        {
            auto* next = child->getNextElement();
            if (child->getStringAttribute ("id") == "lamp")
                element.removeChildElement (child, true);
            else
                self (self, *child);
            child = next;
        }
    };
    walk (walk, xml);
}

inline const juce::Drawable* cap (bool ivory, State state, int width)
{
    // Bounded message-thread-only cache: no parsing or allocations on the
    // usual repaint path; a resized window cannot accumulate unbounded assets.
    struct Entry
    {
        int width = 0;
        bool ivory = false;
        State state = State::normal;
        std::unique_ptr<juce::Drawable> drawable;
    };
    static std::array<Entry, 192> cache;
    static size_t next = 0;
    for (const auto& e : cache)
        if (e.width == width && e.ivory == ivory && e.state == state)
            return e.drawable.get();
    auto& e = cache[next++ % cache.size()];
    const auto data = bytes (ivory, state);
    auto xml = juce::parseXML (juce::String::fromUTF8 (
        static_cast<const char*> (data.data), data.size));
    if (xml != nullptr)
    {
        adapt (*xml, width);
        e.drawable = juce::Drawable::createFromSVG (*xml);
    }
    else e.drawable.reset();
    e.width = width;
    e.ivory = ivory;
    e.state = state;
    return e.drawable.get();
}

struct Style
{
    bool ivory = false;
    bool active = false;
    bool enabled = true;
    bool lamp = false;
    bool lit = false;
    bool pressed = false;
    bool hover = false;
    bool focus = false;
    bool fxSlot = false;
    juce::Colour signal { 0xff65d9eb };
};

inline State stateFor (const Style& s)
{
    return ! s.enabled ? State::disabled : s.pressed ? State::pressed
                        : s.active ? State::active : State::normal;
}
inline void draw (juce::Graphics& g, juce::Rectangle<float> area, const Style& s)
{
    if (area.getWidth() < 8.0f || area.getHeight() < 10.0f) return;
    const float scale = area.getHeight() / 28.0f;
    const int width = juce::jmax (16, juce::roundToInt (area.getWidth() / scale));
    if (const auto* d = cap (s.ivory, stateFor (s), width))
        d->drawWithin (g, area, juce::RectanglePlacement::stretchToFit, 1.0f);
    else
    {
        g.setColour (juce::Colour (s.ivory ? 0xff818d90 : 0xff333d43)
                         .withAlpha (s.enabled ? 1.0f : 0.43f));
        g.fillRoundedRectangle (area.reduced (1.5f), 2.0f);
    }

    // Compact keys may have no room for a separate lamp. Keep state visible
    // through a restrained cyan inset, without raising the approved V3 cap.
    if (s.active && s.enabled && !s.ivory && !s.fxSlot && (!s.lamp || area.getWidth() < 46.0f))
    {
        g.setColour (s.signal.withAlpha (0.13f));
        g.fillRoundedRectangle (area.reduced (3.0f * scale, 3.8f * scale), 1.5f * scale);
    }
    if (s.hover && s.enabled && !s.pressed)
    {
        g.setColour (juce::Colours::white.withAlpha (0.055f));
        g.fillRoundedRectangle (area.reduced (3.5f * scale, 4.5f * scale), 1.5f * scale);
    }
    if (s.lamp && area.getWidth() >= 46.0f)
    {
        const float lx = area.getRight() - 11.6f * scale;
        const float ly = area.getY() + (s.pressed ? 6.45f : 4.85f) * scale;
        const juce::Rectangle<float> seat (lx, ly, 7.0f * scale, 2.9f * scale);
        const float a = s.enabled ? 1.0f : 0.43f;
        g.setColour (juce::Colour (s.ivory ? 0xff697577 : 0xff0d171b).withAlpha (a));
        g.fillRoundedRectangle (seat, scale);
        const auto lamp = seat.reduced (0.65f * scale, 0.5f * scale);
        auto colour = s.lit ? s.signal : juce::Colour (0xff344045);
        juce::ColourGradient light (colour.brighter (s.lit ? 0.55f : 0.0f), lamp.getX(), lamp.getY(),
                                    colour.darker (0.22f), lamp.getX(), lamp.getBottom(), false);
        light.multiplyOpacity (a);
        g.setGradientFill (light);
        g.fillRoundedRectangle (lamp, 0.65f * scale);
    }
    if (s.fxSlot)
    {
        g.setColour (s.signal.withAlpha (s.enabled ? 0.90f : 0.35f));
        g.fillRoundedRectangle (area.getX() + 4.5f * scale, area.getY() + 6.0f * scale,
                               1.5f * scale, area.getHeight() - 12.0f * scale, 0.7f * scale);
    }
    if (s.focus)
    {
        g.setColour (juce::Colour (0xff65d9eb));
        g.drawRoundedRectangle (area.reduced (0.7f), 2.5f, 1.0f);
    }
}

inline Style styleFor (juce::Button& button, bool hover, bool down)
{
    const auto& props = button.getProperties();
    const bool slot = static_cast<bool> (props["sc220FxSlot"]);
    const bool power = static_cast<bool> (props["sc220FxPower"]);
    const bool menu = static_cast<bool> (props["sc220FxMenu"]);
    const bool loaded = static_cast<bool> (props["sc220FxLoaded"]);
    const bool fxActive = loaded && !static_cast<bool> (props["sc220FxBypassed"]);
    const auto label = button.getButtonText();
    const bool live = label == "GO LIVE" || label == "LIVE";
    const bool mute = label == "MUTE" || label == "MUTED";
    Style s;
    s.ivory = live; // Muted silver only for the primary transport action.
    s.enabled = button.isEnabled();
    s.active = slot || power ? fxActive : !menu && button.getToggleState();
    s.pressed = down && s.enabled;
    s.hover = hover;
    s.focus = button.hasKeyboardFocus (false);
    s.fxSlot = slot;
    s.lamp = !slot && !menu && (live || mute || button.getClickingTogglesState());
    s.lit = live || s.active;
    if (live) s.signal = juce::Colour (s.active ? 0xff3ac985 : 0xffe4b34b);
    else if (mute)
    {
        const auto phase = static_cast<float> (std::fmod (juce::Time::getMillisecondCounterHiRes(), 900.0) / 900.0);
        const auto pulse = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * phase);
        s.signal = juce::Colour (0xffe05b55).interpolatedWith (juce::Colour (0xffffb5a6), pulse * 0.45f);
    }
    else if (slot) s.signal = juce::Colour (fxActive ? 0xff65d9eb : loaded ? 0xffe4b34b : 0xff77858e);
    return s;
}
inline void drawText (juce::Graphics& g, juce::TextButton& button, juce::Font font, const Style& s)
{
    const auto& props = button.getProperties();
    const bool power = static_cast<bool> (props["sc220FxPower"]);
    auto ink = juce::Colour (s.ivory ? 0xff11191e : 0xfff1f3f3);
    if (s.active && !s.ivory && !s.fxSlot && (power || !s.lamp || button.getWidth() < 46))
        ink = juce::Colour (0xffbdf7ff);
    const auto label = button.getButtonText();
    if (s.active && (label == "MUTE" || label == "MUTED"))
        ink = juce::Colour (0xfff18b85);
    g.setColour (ink.withAlpha (s.enabled ? 1.0f : 0.45f));
    g.setFont (font);
    auto r = button.getLocalBounds().reduced (s.fxSlot ? 9 : 3, 2);
    if (s.lamp && button.getWidth() >= 46) r.removeFromRight (8);
    if (s.pressed) r.translate (0, 1);
    g.drawFittedText (button.getButtonText(), r,
                      s.fxSlot ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.82f);
}
} // namespace sc220::buttonArt

#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <array>
#include "SC220MeterPeakHold.h"

namespace sc220::meter
{
struct Geometry
{
    int count = 0, width = 0, pitch = 0, bottom = 0, x = 0;
    static constexpr int channelStride = 12;
    juce::Rectangle<int> cell (int channel, int index) const noexcept
    {
        return {x+channel*channelStride, bottom-index*pitch-2*width, width, 2*width};
    }
};
inline Geometry geometry (juce::Rectangle<int> bounds) noexcept
{
    auto area = bounds.withWidth(juce::jmin(32,bounds.getWidth())).reduced(2);
    area.removeFromTop(16);
    if (area.getHeight()<12 || area.getWidth()<19) return {};
    Geometry g;
    // Quantise the geometry once for both channels. A 12-logical-pixel
    // horizontal stride and 12/16/20 row pitch share the physical pixel
    // phase at common Windows 100/125/150/175/200% DPI scales.
    const int h = area.getHeight();
    g.pitch = h<220 ? 12 : h<480 ? 16 : 20;
    g.width = juce::jmin(g.pitch/2-1, area.getWidth()-Geometry::channelStride);
    g.count = juce::jmin(48,h/g.pitch);
    if (g.width<3 || g.count<1) return {};
    const int span = Geometry::channelStride+g.width;
    g.x = area.getX()+(area.getWidth()-span)/2;
    const int used = (g.count-1)*g.pitch+2*g.width;
    g.bottom = area.getY()+(h-used)/2+used;
    return g;
}
inline float normalised (float db) noexcept
{
    return std::isfinite(db) ? juce::jlimit(0.0f,1.0f,(db+60.0f)/66.0f) : 0.0f;
}
// Meter ticks follow the existing linear dB mapping, including its +6 dB
// internal over-range. The scale refers to signal level, not fader gain.
inline int scaleY (const Geometry& g, float db) noexcept
{
    return g.bottom-juce::roundToInt(normalised(db)*float(g.count*g.pitch));
}
struct ScaleMark
{
    int db=0, y=0;
    juce::Rectangle<int> caption;
    bool visible=false;
};
inline std::array<ScaleMark,9> scaleMarks (juce::Rectangle<int> bounds, const Geometry& g)
{
    std::array<ScaleMark,9> result{};
    if (bounds.getWidth()<48 || g.count==0) return result;
    const int x=bounds.getX()+28;
    // Prioritise 0 and endpoints, then add remaining labels if they fit.
    // Ticks stay at the calibrated coordinate; only caption centres may shift.
    constexpr int values[]{0,6,-60,-12,-24,-36,-48,-6,-18};
    for (size_t i=0;i<result.size();++i)
    {
        auto& m=result[i];
        m.db=values[i];
        m.y=scaleY(g,float(m.db));
        const int top=juce::jlimit(bounds.getY()+12,bounds.getBottom()-11,m.y-5);
        m.caption={x+4,top,bounds.getRight()-x-5,11};
        m.visible=true;
        for(size_t j=0;j<i;++j)
            if(result[j].visible && result[j].caption.expanded(0,1).intersects(m.caption))
                m.visible=false;
    }
    return result;
}
inline void drawScale (juce::Graphics& gr, juce::Rectangle<int> bounds,
                       const Geometry& g, juce::Font font, juce::Colour ink)
{
    if (bounds.getWidth()<48 || g.count==0) return;
    const int x=bounds.getX()+28;
    gr.setFont(font.withHeight(9.0f));
    gr.setColour(ink.withAlpha(0.85f));
    gr.drawFittedText("dB", {x,bounds.getY(),bounds.getRight()-x-1,11},
                      juce::Justification::centredRight,1);
    for (const auto& m : scaleMarks(bounds,g))
    {
        if (!m.visible) continue;
        const bool reference=m.db==0;
        gr.setColour(ink.withAlpha(reference?0.92f:0.46f));
        gr.fillRect(x,m.y,reference?4:3,1);
        gr.setColour(reference?juce::Colour(0xffe2e9ed):ink.withAlpha(0.88f));
        const char* label=m.db==6?"+6":m.db==0?"0":m.db==-6?"-6":m.db==-12?"-12":
                          m.db==-18?"-18":m.db==-24?"-24":m.db==-36?"-36":m.db==-48?"-48":"-60";
        gr.drawFittedText(label,m.caption,juce::Justification::centredRight,1);
    }
}
// Continuous, position-locked ramp, including the upper warning region.
// Keep the existing dB mapping and peak marker quantisation unchanged.
inline juce::Colour segmentColour (int index, int count, juce::Colour green,
                                  juce::Colour amber, juce::Colour red) noexcept
{
    // Explicit endpoint values avoid floating-point cancellation in the
    // final stop and platform-dependent packed 8-bit interpolation.
    if (count<=1 || index>=count-1) return red;
    if (index<=0) return juce::Colour(0xff1fa34b);
    const float t=float(index)/float(count-1);
    const auto mix=[](juce::Colour a,juce::Colour b,float f)
    {
        const auto channel=[f](int x,int y) { return static_cast<juce::uint8>(
            juce::jlimit(0,255,juce::roundToInt(float(x)+float(y-x)*f))); };
        return juce::Colour(channel(a.getRed(),b.getRed()),
                            channel(a.getGreen(),b.getGreen()),
                            channel(a.getBlue(),b.getBlue()));
    };
    const auto emerald = juce::Colour(0xff1fa34b);
    const auto lime = juce::Colour(0xffb8dc38);
    const auto yellow = juce::Colour(0xfff1db35);
    const auto orange = juce::Colour(0xffff802b);
    if (t <= 0.36f) return mix(emerald,green,t/0.36f);
    if (t <= 0.60f) return mix(green,lime,(t-0.36f)/0.24f);
    if (t <= 0.72f) return mix(lime,yellow,(t-0.60f)/0.12f);
    if (t <= 0.84f) return mix(yellow,amber,(t-0.72f)/0.12f);
    if (t <= 0.93f) return mix(amber,orange,(t-0.84f)/0.09f);
    return mix(orange,red,juce::jlimit(0.0f,1.0f,(t-0.93f)/0.07f));
}
inline int activeCount (float db, int count) noexcept
{
    return juce::roundToInt(normalised(db)*float(count));
}
inline int markerIndex (float heldDb, int active, int count) noexcept
{
    const int held = activeCount(heldDb,count);
    return held>active ? held-1 : -1;
}
struct Lens
{
    juce::Colour body, highlight, lower, side;
};
inline Lens lens (juce::Colour colour, bool lit) noexcept
{
    // Opaque tinted diffuser: a soft top reflection and a darker lower
    // edge. No bloom, blur, stroke, gradient allocation or alpha stacking.
    const auto dark = juce::Colour(0xff10171b);
    const auto face = lit ? colour : dark.interpolatedWith(colour,0.09f);
    return {face,
            face.interpolatedWith(juce::Colours::white,lit?0.27f:0.045f),
            face.interpolatedWith(juce::Colours::black,lit?0.23f:0.15f),
            face.interpolatedWith(juce::Colours::black,lit?0.32f:0.18f)};
}
inline void drawCell (juce::Graphics& graphics, juce::Rectangle<int> cell, const Lens& style)
{
    graphics.setColour(style.body);
    graphics.fillRect(cell);
    // A narrow darker flank and lit edge emulate the rectangular diffuser
    // in the reference, while keeping all primitives integer-aligned.
    graphics.setColour(style.side);
    graphics.fillRect(cell.withX(cell.getRight()-1).withWidth(1));
    graphics.setColour(style.highlight);
    graphics.fillRect(cell.withWidth(1).withTrimmedTop(1).withTrimmedBottom(1));
    graphics.fillRect(cell.withHeight(1));
    graphics.setColour(style.lower);
    graphics.fillRect(cell.withY(cell.getBottom()-1).withHeight(1));
}
inline void draw (juce::Graphics& graphics, juce::Rectangle<int> bounds,
                  float left, float right, juce::Font labelFont,
                  juce::Colour label, juce::Colour green, juce::Colour amber, juce::Colour red,
                  float heldLeft = -120.0f, float heldRight = -120.0f)
{
    const auto g = geometry(bounds);
    if (g.count==0) return;
    // Build each row's material once for both columns. Fixed stack storage,
    // no per-cell gradients, filters, image allocation or locks.
    std::array<Lens,48> off{}, on{};
    for (int i=0;i<g.count;++i)
    {
        const auto c = segmentColour(i,g.count,green,amber,red);
        off[static_cast<size_t>(i)] = lens(c,false);
        on[static_cast<size_t>(i)] = lens(c,true);
    }
    drawScale(graphics,bounds,g,labelFont,label);
    graphics.setFont(labelFont);
    // One opaque recess gives both lens columns an identical background.
    graphics.setColour(juce::Colour(0xff10171b));
    graphics.fillRect(g.cell(0,g.count-1).getUnion(g.cell(1,0)).expanded(1,1));
    for (int ch=0;ch<2;++ch)
    {
        const auto first = g.cell(ch,0);
        graphics.setColour(label);
        graphics.drawFittedText(ch==0?"L":"R",
            {first.getCentreX()-6,bounds.getY()+2,12,16},
            juce::Justification::centred,1);
        const int active = activeCount(ch==0?left:right,g.count);
        const int marker = markerIndex(ch==0?heldLeft:heldRight,active,g.count);
        for (int i=0;i<g.count;++i)
        {
            const auto row = static_cast<size_t>(i);
            drawCell(graphics,g.cell(ch,i),(i<active || i==marker)?on[row]:off[row]);
        }
    }
}
}

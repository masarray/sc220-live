#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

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
    auto area = bounds.reduced(2);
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
struct Lens
{
    juce::Colour body, highlight, lower;
};
inline Lens lens (juce::Colour colour, bool lit) noexcept
{
    // Opaque tinted diffuser: a soft top reflection and a darker lower
    // edge. No bloom, blur, stroke, gradient allocation or alpha stacking.
    const auto dark = juce::Colour(0xff10171b);
    const auto face = lit ? colour : dark.interpolatedWith(colour,0.14f);
    return {face,
            face.interpolatedWith(juce::Colours::white,lit?0.24f:0.055f),
            face.interpolatedWith(juce::Colours::black,lit?0.24f:0.18f)};
}
inline void drawCell (juce::Graphics& graphics, juce::Rectangle<int> cell, const Lens& style)
{
    graphics.setColour(style.body);
    graphics.fillRect(cell);
    graphics.setColour(style.highlight);
    graphics.fillRect(cell.withHeight(1));
    graphics.setColour(style.lower);
    graphics.fillRect(cell.withY(cell.getBottom()-1).withHeight(1));
}
inline void draw (juce::Graphics& graphics, juce::Rectangle<int> bounds,
                  float left, float right, juce::Font labelFont,
                  juce::Colour label, juce::Colour green, juce::Colour amber, juce::Colour red)
{
    const auto g = geometry(bounds);
    if (g.count==0) return;
    const Lens off[] {lens(green,false),lens(amber,false),lens(red,false)};
    const Lens on[] {lens(green,true),lens(amber,true),lens(red,true)};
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
        const int active = juce::roundToInt(normalised(ch==0?left:right)*float(g.count));
        for (int i=0;i<g.count;++i)
        {
            // Same nominal thresholds and normalized dB mapping as before.
            const int zone = (i+1)*25>22*g.count ? 2 : (i+1)*25>18*g.count ? 1 : 0;
            drawCell(graphics,g.cell(ch,i),i<active?on[zone]:off[zone]);
        }
    }
}
}

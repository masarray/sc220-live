#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace sc220::meter
{
struct Geometry
{
    int count = 0;
    float width = 0.0f, pitch = 0.0f, bottom = 0.0f, x = 0.0f, gap = 3.0f;
    juce::Rectangle<float> cell (int channel, int index) const noexcept
    {
        return {x+float(channel)*(width+gap),
                bottom-(float(index)+1.0f)*pitch+(pitch-2.0f*width)*0.5f,
                width,2.0f*width};
    }
};
inline Geometry geometry (juce::Rectangle<int> bounds) noexcept
{
    auto area = bounds.toFloat().reduced(2.0f);
    area.removeFromTop(16.0f);
    if (area.getHeight()<12.0f || area.getWidth()<7.0f) return {};
    Geometry g;
    // Keep a useful visual resolution as the viewport grows; use portrait
    // cells (height = exactly twice width) rather than stretching squares.
    g.count = juce::jlimit(12,48,juce::roundToInt(area.getHeight()/15.0f));
    g.pitch = area.getHeight()/float(g.count);
    g.width = juce::jmin((g.pitch-1.5f)*0.5f,(area.getWidth()-g.gap)*0.5f);
    if (g.width<=0.0f) return {};
    g.x = area.getCentreX()-(2.0f*g.width+g.gap)*0.5f;
    g.bottom = area.getBottom();
    return g;
}
inline float normalised (float db) noexcept
{
    return std::isfinite(db) ? juce::jlimit(0.0f,1.0f,(db+60.0f)/66.0f) : 0.0f;
}
inline void draw (juce::Graphics& graphics, juce::Rectangle<int> bounds,
                  float left, float right, juce::Font labelFont,
                  juce::Colour label, juce::Colour green, juce::Colour amber, juce::Colour red)
{
    const auto g = geometry(bounds);
    if (g.count==0) return;
    graphics.setFont(labelFont);
    for (int ch=0;ch<2;++ch)
    {
        const auto first = g.cell(ch,0);
        const auto last = g.cell(ch,g.count-1);
        // Plain recessed seat, no outline, blur, or decorative vertical lines.
        graphics.setColour(juce::Colour(0xff10171b));
        graphics.fillRect(first.getUnion(last).expanded(0.75f,0.5f));
        graphics.setColour(label);
        graphics.drawFittedText(ch==0?"L":"R",
            juce::Rectangle<float>(first.getCentreX()-6.0f,float(bounds.getY()+2),12.0f,16.0f).toNearestInt(),
            juce::Justification::centred,1);
        const int active = juce::roundToInt(normalised(ch==0?left:right)*float(g.count));
        for (int i=0;i<g.count;++i)
        {
            // Preserve the old 25-segment color-zone fractions (18/25,22/25)
            // independent of the display's adaptive number of cells.
            const auto colour = (i+1)*25>22*g.count ? red
                              : (i+1)*25>18*g.count ? amber : green;
            graphics.setColour(i<active?colour:colour.withAlpha(0.13f));
            graphics.fillRect(g.cell(ch,i));
        }
    }
}
}

#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
namespace sc220::geometry
{
using Rect = juce::Rectangle<int>;
struct Sections { Rect header, footer, input, mic, music, signature, master; };
inline Sections sections (Rect body)
{
    Sections s;
    s.header = body.removeFromTop (42);
    s.footer = body.removeFromBottom (25);
    body = body.reduced (8,7);
    constexpr int gap = 6;
    const int total = body.getWidth()-2*gap;
    s.input = body.removeFromLeft (juce::roundToInt (total*0.40f));
    body.removeFromLeft (gap);
    s.signature = body.removeFromLeft (juce::roundToInt (total*0.32f));
    body.removeFromLeft (gap);
    s.master = body;
    auto input = s.input;
    s.mic = input.removeFromLeft ((input.getWidth()-gap)/2);
    input.removeFromLeft (gap);
    s.music = input;
    return s;
}
struct InputBands
{
    Rect source, knob, knobLabel, rack, well, levelLabel, meter, fader, dualLeft, dualRight, bottom;
    int rackRowHeight = 18;
};
inline InputBands input (Rect strip)
{
    const int y = strip.getY();
    InputBands b;
    b.source = strip.reduced (8, 0).withY (y+29).withHeight (24);
    // Keep native editable value box but allocate a larger dial above it.
    // A narrow/tall window cannot steal horizontal room from the right controls.
    const int size = juce::jlimit (80,104,80+juce::jmin (
        juce::jmax (0,strip.getHeight()-459)/10, juce::jmax (0,strip.getWidth()-183)/3));
    b.knob = {strip.getX()+8,y+55,size,size};
    b.knobLabel = {b.knob.getRight()+6,b.knob.getY(),strip.getRight()-b.knob.getRight()-14,15};
    b.rackRowHeight = juce::jlimit (18,24,18+juce::jmax (0,strip.getHeight()-459)/60);
    b.rack = strip.reduced (8,0).withY (b.knob.getBottom()+2).withHeight (22+3*b.rackRowHeight);
    b.well = strip.reduced (8,0).withTop (b.rack.getBottom()+4).withBottom (strip.getBottom()-33);
    b.levelLabel = b.well.reduced (6,0).withY (b.well.getY()+3).withWidth (42).withHeight (14);
    auto lanes = b.well.reduced (7,0).withTop (b.well.getY()+22).withBottom (b.well.getBottom()-6);
    b.meter = lanes.removeFromLeft (32);
    lanes.removeFromLeft (7);
    b.fader = lanes;
    auto dual = lanes.withTrimmedBottom (10);
    b.dualLeft = dual.removeFromLeft ((dual.getWidth()-4)/2);
    dual.removeFromLeft (4);
    b.dualRight = dual;
    b.bottom = strip.reduced (8,0).withY (strip.getBottom()-28).withHeight (21);
    return b;
}
struct DspBands
{
    Rect spectrum, bay, heading, preset, power;
    std::array<Rect,5> knobs;
};
inline DspBands dsp (Rect panel)
{
    DspBands b;
    const int graphH = juce::jlimit (116,280,juce::roundToInt (panel.getHeight()*0.26f));
    b.spectrum = panel.reduced (8,0).withY (panel.getY()+29).withHeight (graphH);
    b.bay = panel.reduced (8,0).withTop (b.spectrum.getBottom()+7).withBottom (panel.getBottom()-8);
    b.heading = b.bay.reduced (7,0).withY (b.bay.getY()+2).withHeight (17);
    auto row = b.bay.reduced (7,0).withY (b.heading.getBottom()+3).withHeight (24);
    b.power = row.removeFromRight (80);
    row.removeFromRight (5);
    b.preset = row;
    auto bank = b.bay.reduced (7,0).withTop (row.getBottom()+4).withBottom (b.bay.getBottom()-3);
    auto upper = bank.removeFromTop ((bank.getHeight()-4)/2);
    bank.removeFromTop (4);
    const auto lower = bank;
    const int size = juce::jmax (1,juce::jmin (118,upper.getWidth()/3-8,
                                              juce::jmin (upper.getHeight(),lower.getHeight())-34));
    for (int i=0;i<5;++i)
    {
        const auto r = i<3 ? upper : lower;
        const int count = i<3 ? 3 : 2, index = i<3 ? i : i-3;
        const int cell = r.getWidth()/count;
        b.knobs[static_cast<size_t>(i)] = {r.getX()+index*cell+(cell-size)/2,
                                           r.getY()+17+(r.getHeight()-34-size)/2,size,size};
    }
    return b;
}
inline bool valid (Rect strip, Rect panel)
{
    const auto b = input (strip);
    const auto d = dsp (panel);
    const auto contains = [](Rect a,Rect c) { return !c.isEmpty() && a.contains(c); };
    if (!contains(strip,b.source) || !contains(strip,b.knob) || !contains(strip,b.knobLabel)
        || !contains(strip,b.rack) || !contains(strip,b.well) || !contains(strip,b.bottom)
        || !contains(b.well,b.levelLabel) || !contains(b.well,b.meter)
        || !contains(b.well,b.fader) || !contains(b.fader,b.dualLeft) || !contains(b.fader,b.dualRight)
        || b.source.intersects(b.knob) || b.knob.intersects(b.knobLabel) || b.knob.intersects(b.rack) || b.knobLabel.intersects(b.rack)
        || b.rack.intersects(b.well) || b.well.intersects(b.bottom)
        || b.meter.intersects(b.fader) || b.dualLeft.intersects(b.dualRight)
        || !contains(panel,d.spectrum) || !contains(panel,d.bay)
        || !contains(d.bay,d.preset) || !contains(d.bay,d.power) || d.preset.intersects(d.power))
        return false;
    for (const auto k : d.knobs)
    {
        const auto label = k.withY(k.getY()-17).withHeight(16);
        const auto value = k.withY(k.getBottom()+1).withHeight(16);
        if (!contains(d.bay,k) || !contains(d.bay,label) || !contains(d.bay,value)
            || label.intersects(d.preset) || label.intersects(d.power)
            || k.getWidth()!=d.knobs[0].getWidth()) return false;
    }
    return true;
}
}

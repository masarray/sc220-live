#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cstdlib>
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
    // The odd pixel belongs to the gutter, not to either channel strip.
    s.music = input.removeFromRight (s.mic.getWidth());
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
    b.meter = lanes.removeFromLeft (48);
    lanes.removeFromLeft (3);
    b.fader = lanes;
    auto dual = lanes.withTrimmedBottom (10);
    b.dualLeft = dual.removeFromLeft ((dual.getWidth()-4)/2);
    dual.removeFromLeft (4);
    b.dualRight = dual;
    b.bottom = strip.reduced (8,0).withY (strip.getBottom()-28).withHeight (21);
    return b;
}
struct OutputBands
{
    Rect loudness, stream, monitor, meter, fader, mute;
};
inline OutputBands output (Rect master, Rect referenceMeter)
{
    OutputBands b;
    const int loudH = juce::jlimit (92,126,juce::roundToInt (master.getHeight()*0.20f));
    b.loudness = master.reduced (10,0).withY (master.getY()+34).withHeight (loudH);
    auto buses = master.reduced (12,0).withTop (b.loudness.getBottom()+33)
                     .withBottom (master.getBottom()-10);
    // At minimum width the scaled meter needs 16 extra pixels; give the
    // broadcast fader precedence over the more compact monitor controls.
    b.stream = buses.removeFromLeft (juce::jmax (130,(buses.getWidth()-10)/2));
    buses.removeFromLeft (10);
    b.monitor = buses;
    // All three meters share precisely the same vertical span and width.
    b.meter = referenceMeter.withX (b.stream.getX()+1);
    b.fader = {b.meter.getRight()+5,b.meter.getY(),
               b.stream.getRight()-b.meter.getRight()-6,b.meter.getHeight()};
    b.mute = b.stream.withY (master.getBottom()-35).withHeight (22);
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
    // Equal diameter; four corners and a true center. Reserve both
    // caption bands and a horizontal gap between the three columns.
    const int size = juce::jmax (1,juce::jmin (118,(bank.getWidth()-16)/3,
                                              (bank.getHeight()-70)/2));
    const int left = bank.getX()+4, right = bank.getRight()-4-size;
    const int top = bank.getY()+17, bottom = bank.getBottom()-17-size;
    const int middleX = bank.getCentreX()-size/2;
    const int middleY = bank.getCentreY()-size/2;
    // Keep index-to-parameter mapping: Enhance, Bass, Treble, Body, Stereo.
    b.knobs = {{ {middleX,middleY,size,size}, {left,top,size,size},
                 {right,top,size,size}, {left,bottom,size,size},
                 {right,bottom,size,size} }};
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
    const auto& k = d.knobs;
    if (k[1].getX()!=k[3].getX() || k[2].getX()!=k[4].getX()
        || k[1].getY()!=k[2].getY() || k[3].getY()!=k[4].getY()
        || std::abs (2*k[0].getCentreX()-k[1].getCentreX()-k[2].getCentreX())>1
        || std::abs (2*k[0].getCentreY()-k[1].getCentreY()-k[3].getCentreY())>1)
        return false;
    for (size_t i=0;i<k.size();++i)
        for (size_t j=i+1;j<k.size();++j)
            if (k[i].expanded(0,17).intersects(k[j].expanded(0,17))) return false;
    return true;
}
}

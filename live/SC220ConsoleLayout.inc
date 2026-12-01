// Native SC220 main window: single layout pass, all passive painting derives
// from these same section/child bounds. Existing controls and callbacks remain.
namespace {
void consolePlate (juce::Graphics& g, juce::Rectangle<int> bounds)
{
    const auto r = bounds.toFloat();
    juce::ColourGradient face (juce::Colour (0xff262e35), r.getCentreX(), r.getY(),
                                juce::Colour (0xff151b20), r.getCentreX(), r.getBottom(), false);
    face.addColour (0.18, juce::Colour (0xff20282e));
    g.setGradientFill (face);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colour (0xff363f46));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.5f, 1.0f);
    g.setColour (juce::Colour (0xff48535a).withAlpha (0.45f));
    g.drawHorizontalLine (bounds.getY() + 1, r.getX() + 5.0f, r.getRight() - 5.0f);
}
void consoleInset (juce::Graphics& g, juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty()) return;
    const auto r = bounds.toFloat();
    g.setColour (juce::Colour (0xff0c1216));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colour (0xff39434a));
    g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f);
    g.setColour (juce::Colour (0xff05080a));
    g.drawHorizontalLine (bounds.getY() + 1, r.getX() + 4.0f, r.getRight() - 4.0f);
}
void consoleText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
                  float size, juce::Colour colour, juce::Justification justification)
{
    g.setColour (colour);
    g.setFont (interMediumFont (size));
    g.drawFittedText (text, r, justification, 1, 0.85f);
}
void consoleTitle (juce::Graphics& g, juce::Rectangle<int> area,
                   const juce::String& title, juce::Colour accent)
{
    g.setColour (accent);
    g.fillRoundedRectangle (float (area.getX() + 10), float (area.getY() + 7), 3.0f, 13.0f, 1.0f);
    consoleText (g, title, area.withTrimmedLeft (20).withTrimmedRight (8).withHeight (27),
                 10.5f, juce::Colour (0xffe8eef2), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff39434a));
    g.drawHorizontalLine (area.getY() + 27, float (area.getX() + 8), float (area.getRight() - 8));
}
void consoleStatus (juce::Graphics& g, juce::Rectangle<int> row, bool ready, const juce::String& text)
{
    g.setColour (ready ? palette::green : palette::amber);
    g.fillEllipse (float (row.getX() + 2), float (row.getCentreY() - 3), 6.0f, 6.0f);
    consoleText (g, text, row.withTrimmedLeft (13), 9.0f,
                 juce::Colour (0xffb5bfc6), juce::Justification::centredLeft);
}
void consoleGain (juce::Graphics& g, const juce::Slider& slider, bool compact = false)
{
    const auto r = slider.getBounds().withY (slider.getY() - 19).withHeight (17);
    consoleText (g, juce::String (slider.getValue(), 1) + (compact ? "" : " dB"),
                 r.expanded (compact ? 0 : 7, 0), 11.0f, palette::cyan,
                 juce::Justification::centred);
}
} // namespace

void SC220MainComponent::drawInputSurface (juce::Graphics& g)
{
    const bool connected = looksLikeSc220Input (lastStatus.inputDevice);
    const bool stereo = audioEngine.getInputChannelMode() == 2;
    for (int channel = 0; channel < 2; ++channel)
    {
        const auto strip = channel == 0 ? sc220StripArea : pcStripArea;
        consolePlate (g, strip);
        consoleTitle (g, strip, channel == 0 ? "01  /  MIC · SC220" : "02  /  MUSIC · PC",
                      juce::Colour (channel == 0 ? 0xffe3e5e3 : 0xff579bd1));
        const auto status = strip.reduced (10, 0).withY (strip.getY() + 29).withHeight (17);
        if (channel == 0)
            consoleStatus (g, status, connected, connected ? "SC220 INPUT READY" : "SC220 NOT DETECTED");
        else
            consoleStatus (g, status, lastStatus.pcLoopbackRunning, lastStatus.pcLoopbackRunning
                           ? "WINDOWS LOOPBACK ACTIVE" : "PC CAPTURE NOT READY");
        const auto rack = channelRackAreas[static_cast<size_t> (channel)];
        consoleInset (g, rack);
        consoleText (g, channel == 0 ? "VOICE INSERTS" : "MUSIC INSERTS",
                     rack.reduced (6, 0).withHeight (18), 10.0f, juce::Colour (0xffc4cdd3),
                     juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff34424a));
        g.drawHorizontalLine (rack.getY() + 18, float (rack.getX() + 6), float (rack.getRight() - 6));
        const auto fader = channel == 0 ? sc220Fader.getBounds() : pcFader.getBounds();
        // The full-height meter/fader well is intentionally below the rack.
        consoleInset (g, strip.reduced (9, 0).withTop (fader.getY() - 24)
                          .withBottom (strip.getBottom() - 34));
        consoleText (g, "LEVEL", strip.reduced (11, 0).withY (rack.getBottom() + 3).withHeight (14),
                     9.0f, juce::Colour (0xffa7b3bd), juce::Justification::centredLeft);
    }
    const auto trim = inputTrim.getBounds();
    const auto duck = duckAmount.getBounds();
    consoleText (g, "TRIM", trim.withY (trim.getBottom() + 1).withHeight (13),
                 9.0f, palette::muted, juce::Justification::centred);
    consoleText (g, "SC220 KEY", {duck.getRight()+4,duck.getY()+6,pcStripArea.getRight()-duck.getRight()-10,15},
                 9.0f, palette::muted, juce::Justification::centredLeft);
    consoleText (g, audioEngine.isDuckingEnabled() ? "AUTO DUCK ON" : "AUTO DUCK OFF",
                 {duck.getRight()+4,duck.getY()+24,pcStripArea.getRight()-duck.getRight()-10,17},
                 10.0f, audioEngine.isDuckingEnabled() ? palette::green : palette::muted,
                 juce::Justification::centredLeft);
    consoleText (g, "PC PLAYBACK", pcStripArea.reduced (8,0).withY (pcStripArea.getBottom()-29).withHeight (22),
                 9.0f, palette::muted, juce::Justification::centred);
    if (stereo)
        consoleGain (g, sc220Fader);
    else
    {
        consoleGain (g, sc220MonoLeftFader, true);
        consoleGain (g, sc220MonoRightFader, true);
        consoleText (g, "CH1", sc220MonoLeftFader.getBounds().withY (sc220MonoLeftFader.getBottom() + 1).withHeight (15),
                     9.0f, palette::muted, juce::Justification::centred);
        consoleText (g, "CH2", sc220MonoRightFader.getBounds().withY (sc220MonoRightFader.getBottom() + 1).withHeight (15),
                     9.0f, palette::muted, juce::Justification::centred);
    }
    consoleGain (g, pcFader);
}

void SC220MainComponent::drawSignatureSurface (juce::Graphics& g)
{
    consolePlate (g, signatureArea);
    consoleTitle (g, signatureArea, "03  /  SIGNATURE · PROCESSING", palette::cyan);
    consoleInset (g, spectrumDisplay->getBounds().expanded (3));
    const auto bay = signatureArea.reduced (9, 0).withTop (spectrumDisplay->getBottom() + 8)
                       .withBottom (signatureArea.getBottom() - 9);
    consoleInset (g, bay);
    consoleText (g, "SMART ENHANCER  /  ARSONKUPIK", bay.reduced (8, 0).withHeight (19),
                 10.5f, juce::Colour (0xffdce5e9), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff3c474d));
    g.drawHorizontalLine (presetBox.getBottom() + 5, float (bay.getX() + 8), float (bay.getRight() - 8));
    const char* labels[] { "ENHANCE", "BASS", "TREBLE", "BODY", "STEREO" };
    for (size_t i = 0; i < macroKnobs.size(); ++i)
    {
        const auto& knob = macroKnobs[i];
        const auto bounds = knob.getBounds();
        consoleText (g, labels[i], bounds.withY (bounds.getY() - 17).withHeight (16),
                     10.0f, juce::Colour (0xffbfcbd2), juce::Justification::centred);
        consoleText (g, juce::String (knob.getValue(), 0) + "%",
                     bounds.withY (bounds.getBottom() + 1).withHeight (16),
                     11.0f, palette::cyan, juce::Justification::centred);
    }
}

void SC220MainComponent::drawMasterSurface (juce::Graphics& g)
{
    consolePlate (g, masterArea);
    consoleTitle (g, masterArea, "04  /  MASTER · OUTPUT", juce::Colour (0xffd85254));
    consoleInset (g, masterArea.reduced (9, 0).withTop (masterArea.getY() + 31)
                        .withBottom (loudnessDisplay->getBottom() + 3));
    const auto stream = outputBox.getBounds();
    const auto monitor = monitorOutputBox.getBounds();
    const auto split = (stream.getRight() + monitor.getX()) / 2;
    const auto top = stream.getY() - 23;
    const auto lower = masterArea.reduced (9, 0).withTop (top).withBottom (masterArea.getBottom() - 9);
    consoleInset (g, lower.withRight (split - 3));
    consoleInset (g, lower.withLeft (split + 3));
    consoleText (g, "BROADCAST", stream.withY (top + 4).withHeight (20), 10.5f,
                 juce::Colour (0xffe9edef), juce::Justification::centred);
    consoleText (g, "AUX MONITOR", monitor.withY (top + 4).withHeight (20), 10.5f,
                 juce::Colour (0xffe9edef), juce::Justification::centred);
    consoleGain (g, streamFader);
    const auto knob = monitorKnob.getBounds();
    consoleText (g, "LEVEL", knob.withY (knob.getY() - 16).withHeight (15),
                 9.0f, palette::muted, juce::Justification::centred);
    const bool healthy = lastStatus.monitorRunning && lastStatus.monitorError.isEmpty();
    consoleStatus (g, monitor.withY (masterArea.getBottom() - 28).withHeight (18), healthy,
                   healthy ? "MONITOR ACTIVE" : "MONITOR NOT READY");
}


void SC220MainComponent::drawHeader (juce::Graphics& g)
{
    juce::ColourGradient face (juce::Colour (0xff252e35), 0.0f, 0.0f,
                                juce::Colour (0xff10151a), 0.0f, float (headerArea.getBottom()), false);
    g.setGradientFill (face);
    g.fillRect (headerArea);
    g.setColour (juce::Colour (0xff39434a));
    g.drawHorizontalLine (headerArea.getBottom()-1, 0.0f, float (getWidth()));
    consoleText (g, "SC220 LIVE", {12,0,126,headerArea.getHeight()}, 18.0f,
                 juce::Colour (0xffe8eef2), juce::Justification::centredLeft);
    consoleText (g, "BROADCAST CONSOLE", {145,0,145,headerArea.getHeight()}, 10.0f,
                 palette::muted, juce::Justification::centredLeft);
    const bool stable = looksLikeSc220Input (lastStatus.inputDevice) && lastStatus.deviceOpen
        && lastStatus.outputIsVirtualCable && lastStatus.pcLoopbackRunning && lastStatus.lastError.isEmpty();
    consoleStatus (g, {300,0,110,headerArea.getHeight()}, stable, stable ? "STABLE" : "SETUP");
    const auto clock = lastStatus.sampleRate > 0.0 && lastStatus.bufferSize > 0
        ? juce::String (lastStatus.sampleRate / 1000.0, 1) + " kHz  /  " + juce::String (lastStatus.bufferSize) + " samples"
        : juce::String ("AUDIO OFFLINE");
    consoleText (g, clock, {414,0,juce::jmax (0,goLiveButton.getX()-424),headerArea.getHeight()},
                 10.0f, palette::muted, juce::Justification::centredLeft);
}

void SC220MainComponent::drawFooter (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff0c1115));
    g.fillRect (footerArea);
    g.setColour (juce::Colour (0xff39434a));
    g.drawHorizontalLine (footerArea.getY(), 0.0f, float (getWidth()));
    auto row = footerArea.reduced (10,0);
    const auto path = row.removeFromLeft (juce::roundToInt (row.getWidth()*0.40f));
    consoleText (g, "MIC + MUSIC  >  INSERT FX  >  DSP  >  OUTPUT", path, 9.0f,
                 palette::muted, juce::Justification::centredLeft);
    const bool streaming = ! audioEngine.isOutputMuted();
    const juce::String broadcastState = ! streaming ? "BC OFF"
        : (lastStatus.broadcastRunning ? "BC LIVE"
           : (lastStatus.broadcastError.isNotEmpty() ? "BC ERROR" : "BC WAIT"));
    const auto latency = lastStatus.sampleRate > 0.0
        ? juce::String (lastStatus.totalLatencySamples / lastStatus.sampleRate * 1000.0, 1) + " ms"
        : juce::String ("-- ms");
    const auto health = "ASIO " + latency + "  CPU " + juce::String (lastStatus.cpuPercent, 1)
        + "%  XRUN " + juce::String (lastStatus.callbackDeadlineMisses)
        + "  " + broadcastState + "  DROP " + juce::String (lastStatus.broadcastOverflows);
    consoleText (g, health, row, 9.0f, streaming && ! lastStatus.broadcastRunning ? palette::amber : palette::ink,
                 juce::Justification::centredRight);
}

// SC220_LAYOUT_RESIZE
void SC220MainComponent::resized()
{
    auto body = getLocalBounds();
    headerArea = body.removeFromTop (42);
    footerArea = body.removeFromBottom (25);
    body = body.reduced (8,7);
    const int gap = 6;
    const int total = body.getWidth()-2*gap;
    inputArea = body.removeFromLeft (juce::roundToInt (total*0.371f));
    body.removeFromLeft (gap);
    signatureArea = body.removeFromLeft (juce::roundToInt (total*0.343f));
    body.removeFromLeft (gap);
    masterArea = body;

    const int cy = headerArea.getCentreY();
    closeButton.setBounds (getWidth()-34,cy-12,24,24);
    maximiseButton.setBounds (getWidth()-66,cy-12,24,24);
    minimiseButton.setBounds (getWidth()-98,cy-12,24,24);
    settingsButton.setBounds (getWidth()-138,cy-12,30,24);
    goLiveButton.setBounds (getWidth()-238,cy-13,90,26);

    auto input = inputArea;
    sc220StripArea = input.removeFromLeft ((input.getWidth()-gap)/2);
    input.removeFromLeft (gap);
    pcStripArea = input;
    const int sy = inputArea.getY();
    auto mode = sc220StripArea.reduced (8,0).withY (sy+49).withHeight (22);
    stereoButton.setBounds (mode.removeFromLeft ((mode.getWidth()-3)/2));
    mode.removeFromLeft (3);
    dualMonoButton.setBounds (mode);
    pcSourceBox.setBounds (pcStripArea.reduced (8,0).withY (sy+49).withHeight (24));
    inputTrim.setBounds (sc220StripArea.getX()+8,sy+76,60,60);
    noiseCleanButton.setBounds (sc220StripArea.getX()+78,sy+80,sc220StripArea.getWidth()-86,22);
    learnNoiseButton.setBounds (noiseCleanButton.getBounds().translated (0,25));
    duckAmount.setBounds (pcStripArea.getX()+8,sy+76,60,60);

    const int rackY = sy+141, rackH = 89;
    const int faderY = rackY+rackH+32;
    const int faderBottom = inputArea.getBottom()-49;
    const int faderH = juce::jmax (70,faderBottom-faderY);
    for (int channel=0; channel<2; ++channel)
    {
        const auto strip = channel == 0 ? sc220StripArea : pcStripArea;
        const auto rack = strip.reduced (8,0).withY (rackY).withHeight (rackH);
        const auto c = static_cast<size_t> (channel);
        channelRackAreas[c] = rack;
        for (int slot=0; slot<3; ++slot)
        {
            auto row = rack.reduced (4,0).withY (rackY+20+slot*22).withHeight (20);
            const auto s = static_cast<size_t> (slot);
            channelInsertMenus[c][s].setBounds (row.removeFromRight (19));
            row.removeFromRight (2);
            channelInsertPowers[c][s].setBounds (row.removeFromRight (30));
            row.removeFromRight (2);
            channelInsertButtons[c][s].setBounds (row);
        }
        const auto well = strip.reduced (13,0);
        const auto meter = juce::Rectangle<int> (well.getX()+2,faderY,20,faderH);
        const auto fader = juce::Rectangle<int> (well.getX()+40,faderY,well.getWidth()-42,faderH);
        if (channel == 0)
        {
            sc220Meter->setBounds (meter);
            sc220Fader.setBounds (fader);
            auto dual = juce::Rectangle<int> (well.getX()+28,faderY,well.getWidth()-29,faderH);
            sc220MonoLeftFader.setBounds (dual.removeFromLeft ((dual.getWidth()-4)/2));
            dual.removeFromLeft (4);
            sc220MonoRightFader.setBounds (dual);
            sc220Mute.setBounds (strip.reduced(8,0).withY(strip.getBottom()-29).withHeight(22));
        }
        else
        {
            pcMeter->setBounds (meter);
            pcFader.setBounds (fader);
        }
    }

    const int analyzerHeight = juce::jlimit (138,300,juce::roundToInt (signatureArea.getHeight()*0.315f));
    spectrumDisplay->setBounds (signatureArea.reduced (8,0)
                                 .withY (signatureArea.getY()+34).withHeight (analyzerHeight));
    const int toneTop = spectrumDisplay->getBottom()+8;
    auto preset = signatureArea.reduced (8,0).withY (toneTop+21).withHeight (25);
    enhancerPowerButton.setBounds (preset.removeFromRight (80));
    preset.removeFromRight (6);
    presetBox.setBounds (preset);
    auto bank = signatureArea.reduced (8,0).withTop (presetBox.getBottom()+25)
                     .withBottom (signatureArea.getBottom()-18);
    auto upper = bank.removeFromTop ((bank.getHeight()-13)/2);
    bank.removeFromTop (13);
    const auto lower = bank;
    for (size_t i=0; i<macroKnobs.size(); ++i)
    {
        const int count = i<3 ? 3 : 2;
        const int index = i<3 ? int(i) : int(i)-3;
        const auto row = i<3 ? upper : lower;
        const int cell = row.getWidth()/count;
        const int size = juce::jmin (118,cell-12,row.getHeight()-8);
        macroKnobs[i].setBounds (row.getX()+index*cell+(cell-size)/2,
                                  row.getCentreY()-size/2,size,size);
    }

    const int loudH = juce::jlimit (92,126,juce::roundToInt (masterArea.getHeight()*0.20f));
    loudnessDisplay->setBounds (masterArea.reduced (10,0).withY (masterArea.getY()+34).withHeight (loudH));
    auto buses = masterArea.reduced (12,0).withTop (loudnessDisplay->getBottom()+33)
                             .withBottom (masterArea.getBottom()-10);
    auto stream = buses.removeFromLeft ((buses.getWidth()-10)/2);
    buses.removeFromLeft (10);
    auto monitor = buses;
    outputBox.setBounds (stream.withHeight (25));
    monitorOutputBox.setBounds (monitor.withHeight (25));
    const int masterY = outputBox.getBottom()+28;
    const int masterH = masterArea.getBottom()-49-masterY;
    streamMeter->setBounds (stream.getX()+1,masterY,19,masterH);
    streamFader.setBounds (stream.getX()+24,masterY,stream.getWidth()-25,masterH);
    streamMute.setBounds (stream.withY (masterArea.getBottom()-35).withHeight (22));
    monitorPowerButton.setBounds (monitor.withY (monitor.getY()+30).withHeight (22));
    const int monitorSize = juce::jmin (108,monitor.getWidth()-6,monitor.getHeight()-151);
    monitorKnob.setBounds (monitor.getCentreX()-monitorSize/2,monitorPowerButton.getBottom()+20,
                           monitorSize,monitorSize);
    programMonitorButton.setBounds (monitor.withY (monitorKnob.getBottom()+7).withHeight (22));
    musicCueButton.setBounds (monitor.withY (programMonitorButton.getBottom()+4).withHeight (22));
}

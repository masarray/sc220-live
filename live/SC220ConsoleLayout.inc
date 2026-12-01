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

}
void consoleInset (juce::Graphics& g, juce::Rectangle<int> bounds)
{
    if (bounds.isEmpty()) return;
    const auto r = bounds.toFloat();
    g.setColour (juce::Colour (0xff0c1216));
    g.fillRoundedRectangle (r, 3.0f);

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
    consoleText (g, title, area.withTrimmedLeft (20).withTrimmedRight (8).withHeight (24),
                 10.5f, juce::Colour (0xffe8eef2), juce::Justification::centredLeft);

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
                 r, 11.0f, palette::cyan,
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
        consoleTitle (g, strip, channel == 0 ? "01  /  MIC / SC220" : "02  /  MUSIC / PC",
                      juce::Colour (channel == 0 ? 0xffe3e5e3 : 0xff579bd1));
        const auto status = strip.reduced (10, 0).withY (strip.getY() + 24).withHeight (16);
        if (channel == 0)
            consoleStatus (g, status, connected, connected ? "SC220 INPUT READY" : "SC220 NOT DETECTED");
        else
            consoleStatus (g, status, lastStatus.pcLoopbackRunning, lastStatus.pcLoopbackRunning
                           ? "WINDOWS LOOPBACK ACTIVE" : "PC CAPTURE NOT READY");
        const auto bands = sc220::geometry::input (strip);
        consoleInset (g, bands.rack);
        consoleText (g, "INSERT FX", bands.rack.reduced (6,0).withHeight (15),
                     9.0f, juce::Colour (0xffc4cdd3), juce::Justification::centredLeft);
        consoleInset (g, bands.well);
        consoleText (g, "LEVEL", bands.levelLabel, 9.0f,
                     juce::Colour (0xffa7b3bd), juce::Justification::centredLeft);
    }
    const auto duck = duckAmount.getBounds();
    consoleText (g, "TRIM", sc220::geometry::input(sc220StripArea).knobLabel,
                 9.0f, palette::muted, juce::Justification::centred);
    consoleText (g, "DUCK", sc220::geometry::input(pcStripArea).knobLabel,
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
    consoleTitle (g, signatureArea, "03  /  SIGNATURE / PROCESSING", palette::cyan);
    const auto bands = sc220::geometry::dsp (signatureArea);
    consoleInset (g, bands.bay);
    consoleText (g, "SMART ENHANCER / ARSONKUPIK", bands.heading,
                 10.5f, juce::Colour (0xffdce5e9), juce::Justification::centredLeft);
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
    consoleTitle (g, masterArea, "04  /  MASTER / OUTPUT", juce::Colour (0xffd85254));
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

    consoleText (g, "SC220 LIVE", {12,0,126,headerArea.getHeight()}, 18.0f,
                 juce::Colour (0xffe8eef2), juce::Justification::centredLeft);
    // Restore the original device asset. Reserve an independent header region;
    // selected SC220 input is bright only while its device is actually open.
    const bool connected = looksLikeSc220Input (lastStatus.inputDevice) && lastStatus.deviceOpen;
    if (sc220Image.isValid())
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.setOpacity (connected ? 1.0f : 0.32f);
        const int sx = juce::jmin (36, sc220Image.getWidth()/8);
        const int sy = juce::roundToInt (float(sc220Image.getHeight())*0.245f);
        const int sw = sc220Image.getWidth()-2*sx;
        const int sh = juce::jmin (sc220Image.getHeight()-sy,
                                   juce::roundToInt(float(sc220Image.getHeight())*0.59f));
        const auto cropped = sc220Image.getClippedImage ({sx,sy,sw,sh});
        g.drawImageWithin (cropped, 143, 3, 65, headerArea.getHeight()-6,
                           juce::RectanglePlacement::centred, false);
    }
    consoleStatus (g, {214,0,128,headerArea.getHeight()}, connected,
                   connected ? "SC220 CONNECTED" : "SC220 OFFLINE");
    const bool stable = looksLikeSc220Input (lastStatus.inputDevice) && lastStatus.deviceOpen
        && lastStatus.outputIsVirtualCable && lastStatus.pcLoopbackRunning && lastStatus.lastError.isEmpty();
    consoleStatus (g, {348,0,74,headerArea.getHeight()}, stable, stable ? "STABLE" : "SETUP");
    const auto clock = lastStatus.sampleRate > 0.0 && lastStatus.bufferSize > 0
        ? juce::String (lastStatus.sampleRate / 1000.0, 1) + " kHz  /  " + juce::String (lastStatus.bufferSize) + " samples"
        : juce::String ("AUDIO OFFLINE");
    consoleText (g, clock, {429,0,juce::jmax (0,goLiveButton.getX()-439),headerArea.getHeight()},
                 10.0f, palette::muted, juce::Justification::centredLeft);
}

void SC220MainComponent::drawFooter (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff0c1115));
    g.fillRect (footerArea);

    auto row = footerArea.reduced (10,0);
    const auto path = row.removeFromLeft (juce::roundToInt (row.getWidth()*0.40f));
    consoleText (g, "MIC + MUSIC  >  INSERT FX  >  DSP  >  OUTPUT", path, 10.0f,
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
    consoleText (g, health, row, 10.0f, streaming && ! lastStatus.broadcastRunning ? palette::amber : palette::ink,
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
    settingsButton.setBounds (getWidth()-140,cy-15,34,30);
    goLiveButton.setBounds (getWidth()-238,cy-13,90,26);

    auto input = inputArea;
    sc220StripArea = input.removeFromLeft ((input.getWidth()-gap)/2);
    input.removeFromLeft (gap);
    pcStripArea = input;
    const auto mic = sc220::geometry::input (sc220StripArea);
    const auto music = sc220::geometry::input (pcStripArea);
    auto mode = mic.source;
    stereoButton.setBounds (mode.removeFromLeft ((mode.getWidth()-3)/2));
    mode.removeFromLeft (3);
    dualMonoButton.setBounds (mode);
    pcSourceBox.setBounds (music.source);
    inputTrim.setBounds (mic.knob);
    duckAmount.setBounds (music.knob);
    noiseCleanButton.setBounds (sc220StripArea.getX()+78,mic.knob.getY()+3,sc220StripArea.getWidth()-86,22);
    learnNoiseButton.setBounds (noiseCleanButton.getBounds().translated (0,25));

    for (int channel=0; channel<2; ++channel)
    {
        const auto bands = channel==0 ? mic : music;
        const auto rack = bands.rack;
        const auto c = static_cast<size_t> (channel);
        channelRackAreas[c] = rack;
        for (int slot=0; slot<3; ++slot)
        {
            auto row = rack.reduced (4,0).withY (rack.getY()+16+slot*19).withHeight (18);
            const auto s = static_cast<size_t> (slot);
            channelInsertMenus[c][s].setBounds (row.removeFromRight (19));
            row.removeFromRight (2);
            channelInsertPowers[c][s].setBounds (row.removeFromRight (30));
            row.removeFromRight (2);
            channelInsertButtons[c][s].setBounds (row);
        }
        if (channel == 0)
        {
            sc220Meter->setBounds (bands.meter);
            sc220Fader.setBounds (bands.fader);
            sc220MonoLeftFader.setBounds (bands.dualLeft);
            sc220MonoRightFader.setBounds (bands.dualRight);
            sc220Mute.setBounds (bands.bottom);
        }
        else
        {
            pcMeter->setBounds (bands.meter);
            pcFader.setBounds (bands.fader);
        }
    }
    const auto dsp = sc220::geometry::dsp (signatureArea);
    spectrumDisplay->setBounds (dsp.spectrum);
    presetBox.setBounds (dsp.preset);
    enhancerPowerButton.setBounds (dsp.power);
    for (size_t i=0; i<macroKnobs.size(); ++i)
        macroKnobs[i].setBounds (dsp.knobs[i]);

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

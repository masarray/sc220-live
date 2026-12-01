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
    g.fillRoundedRectangle (float (area.getX() + 10), float (area.getY() + 8), 3.0f, 15.0f, 1.0f);
    consoleText (g, title, area.withTrimmedLeft (20).withTrimmedRight (8).withHeight (31),
                 11.5f, juce::Colour (0xffe8eef2), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff39434a));
    g.drawHorizontalLine (area.getY() + 31, float (area.getX() + 8), float (area.getRight() - 8));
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
        const auto status = strip.reduced (10, 0).withY (strip.getY() + 34).withHeight (19);
        if (channel == 0)
            consoleStatus (g, status, connected, connected ? "SC220 INPUT READY" : "SC220 NOT DETECTED");
        else
            consoleStatus (g, status, lastStatus.pcLoopbackRunning, lastStatus.pcLoopbackRunning
                           ? "WINDOWS LOOPBACK ACTIVE" : "PC CAPTURE NOT READY");
        const auto rack = channelRackAreas[static_cast<size_t> (channel)];
        consoleInset (g, rack);
        consoleText (g, channel == 0 ? "VOICE INSERTS" : "MUSIC INSERTS",
                     rack.reduced (8, 0).withHeight (23), 10.0f, juce::Colour (0xffc4cdd3),
                     juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff34424a));
        g.drawHorizontalLine (rack.getY() + 23, float (rack.getX() + 6), float (rack.getRight() - 6));
        const auto fader = channel == 0 ? sc220Fader.getBounds() : pcFader.getBounds();
        // The full-height meter/fader well is intentionally below the rack.
        consoleInset (g, strip.reduced (9, 0).withTop (fader.getY() - 24)
                          .withBottom (strip.getBottom() - 38));
        consoleText (g, "LEVEL", strip.reduced (11, 0).withY (rack.getBottom() + 4).withHeight (16),
                     9.0f, juce::Colour (0xffa7b3bd), juce::Justification::centredLeft);
    }
    const auto trim = inputTrim.getBounds();
    const auto duck = duckAmount.getBounds();
    consoleText (g, "INPUT TRIM", {trim.getRight()+6,trim.getY()+6,sc220StripArea.getRight()-trim.getRight()-14,18},
                 10.0f, juce::Colour (0xffd0d8dd), juce::Justification::centredLeft);
    if (sc220Image.isValid())
    {
        g.setOpacity (connected ? 0.95f : 0.40f);
        g.drawImageWithin (sc220Image, trim.getRight()+6, trim.getY()+24,
                           juce::jmax (1, sc220StripArea.getRight()-trim.getRight()-14), 33,
                           juce::RectanglePlacement::centred, false);
        g.setOpacity (1.0f);
    }
    consoleText (g, "AUTO DUCK", {duck.getRight()+6,duck.getY()+8,pcStripArea.getRight()-duck.getRight()-14,18},
                 10.0f, juce::Colour (0xffd0d8dd), juce::Justification::centredLeft);
    consoleText (g, "SC220 KEY", {duck.getRight()+6,duck.getY()+28,pcStripArea.getRight()-duck.getRight()-14,18},
                 9.0f, audioEngine.isDuckingEnabled() ? palette::green : palette::muted,
                 juce::Justification::centredLeft);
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
    const auto bay = signatureArea.reduced (9, 0).withTop (spectrumDisplay->getBottom() + 12)
                       .withBottom (signatureArea.getBottom() - 9);
    consoleInset (g, bay);
    consoleText (g, "SMART ENHANCER  /  ARSONKUPIK", bay.reduced (8, 0).withHeight (23),
                 10.5f, juce::Colour (0xffdce5e9), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff3c474d));
    g.drawHorizontalLine (presetBox.getBottom() + 8, float (bay.getX() + 8), float (bay.getRight() - 8));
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
    consoleInset (g, masterArea.reduced (9, 0).withTop (masterArea.getY() + 39)
                        .withBottom (loudnessDisplay->getBottom() + 8));
    const auto stream = outputBox.getBounds();
    const auto monitor = monitorOutputBox.getBounds();
    const auto split = (stream.getRight() + monitor.getX()) / 2;
    const auto top = stream.getY() - 27;
    const auto lower = masterArea.reduced (9, 0).withTop (top).withBottom (masterArea.getBottom() - 9);
    consoleInset (g, lower.withRight (split - 3));
    consoleInset (g, lower.withLeft (split + 3));
    consoleText (g, "BROADCAST", stream.withY (top + 4).withHeight (20), 10.5f,
                 juce::Colour (0xffe9edef), juce::Justification::centred);
    consoleText (g, "AUX MONITOR", monitor.withY (top + 4).withHeight (20), 10.5f,
                 juce::Colour (0xffe9edef), juce::Justification::centred);
    consoleGain (g, streamFader);
    const bool healthy = lastStatus.monitorRunning && lastStatus.monitorError.isEmpty();
    consoleStatus (g, monitor.withY (musicCueButton.getBottom() + 7).withHeight (18), healthy,
                   healthy ? "MONITOR ACTIVE" : "MONITOR NOT READY");
}

// SC220_LAYOUT_RESIZE
void SC220MainComponent::resized()
{
    auto body = getLocalBounds();
    headerArea = body.removeFromTop (52);
    footerArea = body.removeFromBottom (32);
    body = body.reduced (8, 7);
    const int gap = 7;
    const int total = body.getWidth() - 2 * gap;
    inputArea = body.removeFromLeft (juce::roundToInt (total * 0.38f));
    body.removeFromLeft (gap);
    signatureArea = body.removeFromLeft (juce::roundToInt (total * 0.35f));
    body.removeFromLeft (gap);
    masterArea = body;

    const int headerY = headerArea.getCentreY() - 16;
    closeButton.setBounds (getWidth() - 42, headerY, 32, 32);
    maximiseButton.setBounds (getWidth() - 78, headerY, 32, 32);
    minimiseButton.setBounds (getWidth() - 114, headerY, 32, 32);
    settingsButton.setBounds (getWidth() - 158, headerY, 32, 32);
    goLiveButton.setBounds (getWidth() - 276, headerArea.getCentreY() - 18, 108, 36);

    auto input = inputArea;
    sc220StripArea = input.removeFromLeft ((input.getWidth() - gap) / 2);
    input.removeFromLeft (gap);
    pcStripArea = input;
    const int sy = sc220StripArea.getY();
    auto sourceRow = sc220StripArea.reduced (10,0).withY (sy+55).withHeight (25);
    stereoButton.setBounds (sourceRow.removeFromLeft ((sourceRow.getWidth() - 4)/2));
    sourceRow.removeFromLeft (4);
    dualMonoButton.setBounds (sourceRow);
    auto noiseRow = sc220StripArea.reduced (10,0).withY (sy+84).withHeight (25);
    noiseCleanButton.setBounds (noiseRow.removeFromLeft ((noiseRow.getWidth()-4)/2));
    noiseRow.removeFromLeft (4);
    learnNoiseButton.setBounds (noiseRow);
    pcSourceBox.setBounds (pcStripArea.reduced (10,0).withY (sy+55).withHeight (28));
    inputTrim.setBounds (sc220StripArea.getX()+17, sy+110, 74, 76);
    duckAmount.setBounds (pcStripArea.getX()+17, sy+110, 74, 76);

    const int rackY = sy+192;
    constexpr int rackH = 110;
    const int faderY = rackY + rackH + 39;
    const int faderBottom = inputArea.getBottom()-60;
    const int faderH = juce::jmax (70, faderBottom-faderY);
    for (int channel = 0; channel < 2; ++channel)
    {
        const auto strip = channel == 0 ? sc220StripArea : pcStripArea;
        const auto rack = strip.reduced (9,0).withY (rackY).withHeight (rackH);
        const auto c = static_cast<size_t> (channel);
        channelRackAreas[c] = rack;
        for (int slot=0; slot<3; ++slot)
        {
            auto row = rack.reduced (5,0).withY (rackY+27+slot*26).withHeight (24);
            const auto s = static_cast<size_t> (slot);
            channelInsertMenus[c][s].setBounds (row.removeFromRight (22));
            row.removeFromRight (3);
            channelInsertPowers[c][s].setBounds (row.removeFromRight (37));
            row.removeFromRight (3);
            channelInsertButtons[c][s].setBounds (row);
        }
        const int centre = strip.getCentreX();
        if (channel == 0)
        {
            sc220Meter->setBounds (strip.getX()+19, faderY+4, 22, faderH-8);
            sc220Fader.setBounds (centre-28, faderY, 78, faderH);
            const int dualWidth = juce::jmin (55, (strip.getWidth()-65)/2);
            sc220MonoLeftFader.setBounds (centre-dualWidth+5, faderY, dualWidth, faderH);
            sc220MonoRightFader.setBounds (centre+9, faderY, dualWidth, faderH);
            sc220Mute.setBounds (centre-42, strip.getBottom()-32,84,24);
        }
        else
        {
            pcMeter->setBounds (strip.getX()+19, faderY+4,22,faderH-8);
            pcFader.setBounds (centre-28,faderY,78,faderH);
        }
    }

    const int analyzerHeight = juce::jlimit (175, 330, juce::roundToInt (signatureArea.getHeight()*0.39f));
    spectrumDisplay->setBounds (signatureArea.reduced (13,0)
                                 .withY (signatureArea.getY()+40).withHeight (analyzerHeight));
    const int toneTop = spectrumDisplay->getBottom()+12;
    auto preset = signatureArea.reduced (17,0).withY (toneTop+26).withHeight (27);
    enhancerPowerButton.setBounds (preset.removeFromRight (juce::jmin (120,preset.getWidth()/3)));
    preset.removeFromRight (8);
    presetBox.setBounds (preset);
    auto bank = signatureArea.reduced (14,0).withTop (presetBox.getBottom()+28)
                     .withBottom (signatureArea.getBottom()-28);
    auto upper = bank.removeFromTop ((bank.getHeight()-10)/2);
    bank.removeFromTop (10);
    const auto lower = bank;
    for (size_t i=0; i<macroKnobs.size(); ++i)
    {
        const int count = i<3 ? 3 : 2;
        const int index = i<3 ? int(i) : int(i)-3;
        const auto row = i<3 ? upper : lower;
        const int cell = row.getWidth()/count;
        const int size = juce::jmax (40,juce::jmin (118,cell-14,row.getHeight()-26));
        macroKnobs[i].setBounds (row.getX()+index*cell+(cell-size)/2,
                                  row.getCentreY()-size/2,size,size);
    }

    const int loudH = juce::jlimit (144,200,juce::roundToInt (masterArea.getHeight()*0.28f));
    loudnessDisplay->setBounds (masterArea.getCentreX()-loudH/2,
                                masterArea.getY()+42,loudH,loudH);
    auto buses = masterArea.reduced (17,0).withTop (loudnessDisplay->getBottom()+44)
                             .withBottom (masterArea.getBottom()-16);
    auto stream = buses.removeFromLeft ((buses.getWidth()-14)/2);
    buses.removeFromLeft (14);
    auto monitor = buses;
    outputBox.setBounds (stream.withHeight (27));
    monitorOutputBox.setBounds (monitor.withHeight (27));
    const int masterY = juce::jmax (faderY, outputBox.getBottom()+42);
    const int masterH = juce::jmax (70, faderBottom-masterY);
    streamMeter->setBounds (stream.getX()+4,masterY+4,22,masterH-8);
    streamFader.setBounds (stream.getX()+31,masterY,juce::jmin(82,stream.getWidth()-33),masterH);
    streamMute.setBounds (stream.withY (masterArea.getBottom()-32).withHeight (24).reduced(9,0));
    monitorPowerButton.setBounds (monitor.getCentreX()-18,monitor.getY()+37,36,28);
    const int monitorSize = juce::jmin (124,monitor.getWidth()-8,juce::jmax(65,monitor.getHeight()-142));
    monitorKnob.setBounds (monitor.getCentreX()-monitorSize/2,monitorPowerButton.getBottom()+12,
                           monitorSize,monitorSize);
    programMonitorButton.setBounds (monitor.withY (monitorKnob.getBottom()+15).withHeight (25));
    musicCueButton.setBounds (monitor.withY (programMonitorButton.getBottom()+5).withHeight (25));
}

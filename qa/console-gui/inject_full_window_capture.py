"""Inject an offline capture entry point into a disposable generated app TU.
Never edit production sources, start an audio device, or package this binary.
"""
import sys
from pathlib import Path

path = Path(sys.argv[1])
source = path.read_text(encoding="utf-8")
anchor = "    void initialise (const juce::String&) override\n    {"
if source.count(anchor) != 1:
    raise RuntimeError("Unexpected generated application entry point")
capture = r'''
        // QA-only offline native component capture. No device initialisation,
        // VST loading, app properties, tray, or live audio callbacks.
        int result = 0;
        {
            LiveAudioEngine offlineEngine;
            const auto root = juce::File::getCurrentWorkingDirectory();
            for (const int mode : { 2, 1 })
            {
                offlineEngine.setInputChannelMode (mode);
                SC220MainComponent component (offlineEngine, {});
                component.setVisible (true);
                component.setUiActive (false);
                component.refreshAllControls();
                for (const int width : { 960, 1280, 1600 })
                {
                    const int height = width == 960 ? 540 : width == 1280 ? 720 : 900;
                    component.setSize (width, height);
                    // Inspect real visible child bounds, including both input modes.
                    for (auto* child : component.getChildren())
                        if (child->isVisible() && !child->getBounds().isEmpty()
                            && !component.getLocalBounds().contains (child->getBounds()))
                        { result = 24; break; }
                    if (result != 0) break;
                    juce::Image image (juce::Image::RGB, width, height, true,
                                       juce::SoftwareImageType());
                    {
                        juce::Graphics g (image);
                        component.paintEntireComponent (g, true);
                    }
                    int dark = 0, light = 0, chromatic = 0;
                    for (int y = 0; y < height; y += 4)
                        for (int x = 0; x < width; x += 4)
                        {
                            const auto c = image.getPixelAt (x, y);
                            if (c.getBrightness() < 0.25f) ++dark;
                            if (c.getBrightness() > 0.60f) ++light;
                            if (c.getSaturation() > 0.30f && c.getBrightness() > 0.30f)
                                ++chromatic;
                        }
                    if (dark < 1000 || light < 100 || chromatic < 30) { result = 21; break; }
                    const auto name = juce::String (mode == 2 ? "stereo-" : "dual-mono-")
                        + juce::String (width) + "x" + juce::String (height) + ".png";
                    const auto output = root.getChildFile (name);
                    if (output.existsAsFile() && !output.deleteFile()) { result = 22; break; }
                    juce::FileOutputStream stream (output);
                    if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream (image, stream))
                    { result = 23; break; }
                }
                if (result != 0) break;
            }
        }
        setApplicationReturnValue (result);
        quit();
        return;
'''
path.write_text(source.replace(anchor, anchor + "\n" + capture, 1), encoding="utf-8")
print("Injected offline full-window capture into", path)

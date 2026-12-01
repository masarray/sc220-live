# GUI-only fader qualification

This is an isolated JUCE graphics preview of the actual production fader artwork and shared renderer, not the full SC220Live app. It does not link or start the audio engine, ASIO, VST3 host, or device enumeration.

```sh
cmake -S qa/fader-gui -B build-fader-gui -DJUCE_SOURCE_DIR=/path/to/JUCE
cmake --build build-fader-gui --config Release --target SC220FaderGuiPreview --parallel 2
# Execute SC220FaderGuiPreview from its artefacts directory (under xvfb-run on headless Linux).
# Optional first argument: destination PNG path.
```

The PNG compares the prior thumb-only integration with the complete SVG-derived track, bilateral scale, thumb and shadow using the production renderer. Tests use actual JUCE Slider coordinates at 46/60/68 px widths and 158/190/240 px heights; endpoint clipping, role mapping, and SVG decode are checked. Full-app interaction remains a separate check.

## Raised-cap visual qualification
The fixture files are frozen from 9cfbe1a; both rows share the same track, scale, channel roles and values. The only differences are the cap illumination and two solid cast-shadow offsets. The CPU-backed JUCE preview closes its graphics context before PNG encoding and rejects blank images using pixel-content checks. Full-window integration is not covered by this isolated executable.

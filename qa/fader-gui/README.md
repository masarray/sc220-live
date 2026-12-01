# GUI-only fader qualification

This is an isolated JUCE graphics preview of the actual production fader artwork and shared renderer, not the full SC220Live app. It does not link or start the audio engine, ASIO, VST3 host, or device enumeration.

```sh
cmake -S qa/fader-gui -B build-fader-gui -DJUCE_SOURCE_DIR=/path/to/JUCE
cmake --build build-fader-gui --config Release --target SC220FaderGuiPreview --parallel 2
# Execute SC220FaderGuiPreview from its artefacts directory (under xvfb-run on headless Linux).
# Optional first argument: destination PNG path.
```

The PNG compares the previous shipped SVG (including its legacy optical offset) with the three new materials using the production renderer. Artwork decode, role mapping, and cache reuse are checked by the executable. Inspect the index centering, contrast and physical grip at normal size; full-app interaction and clipping at endpoints remain separate checks. The old asset is preserved as the before-comparison fixture only.

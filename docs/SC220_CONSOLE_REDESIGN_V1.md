# SC220-LIVE — Broadcast Console redesign / design contract v1

Status: proposed visual direction; not a full-window implementation. Source baseline: 9cfbe1ac4ad754cbd435adf0dd487c90414a6475. Scope: SC220MainComponent and its effective generated UI, not the legacy Sonkupik LiveMainComponent.

## Evidence and principles
- Mamassian, Knill, Kersten, The perception of cast shadows (1998): cast shadow conveys spatial arrangement. https://doi.org/10.1016/S1364-6613(98)01204-2
- Material elevation: key + ambient shadow. https://m1.material.io/material-design/elevation-shadows.html — adapt to native hardware styling, not Material web cards.
- Yamaha DM3: consistent channel modules and separate main section. https://manual.yamaha.com/pa/mixers/dm3/rm/en-US/6153511691.html
- RME TotalMix: visible separation of hardware input, playback and output. https://docs.rme-audio.com/aoxm/810-1c_totalmix_user_interface/
- SSL Channel Strip 2: console-style dedicated fader scale and consistent control vocabulary. https://support.solidstatelogic.com/hc/en-gb/articles/6887173070877-SSL-Channel-Strip-2-Plug-in-User-Guide
- Elgato Wave Link: separate stream and monitor mixes. https://www.elgato.com/en-WW/s/wave-link
- W3C use-of-color principle (guidance, not desktop compliance certification): redundant text/state icons. https://www.w3.org/WAI/WCAG22/Understanding/use-of-color.html

## Product direction
A native broadcast console: graphite chassis, engraved group labels, thin structural seams, recessed rails, raised satin controls, compact aligned typography. No nested dashboard cards, excessive gradients, animated decoration or giant typography. Color is channel identity, not state: MIC white, MUSIC cobalt, MASTER red. Mute/clipping/error always use separate text/icon/state lamp.

## Workspace 1280 x 720 reference, logical pixels
Header 52; bottom diagnostics 32; margins 12; body 612 high. Proposed working grid x=12..1268: MIC/MUSIC 388 px, DSP 442 px, MASTER/MONITOR 410 px, gaps 8 px. Adapt with minimum widths and responsive breakpoints; no independent paint/resized geometry. Minimum supported viewport must be validated against current platform resize rules before changing them.

| Zone | Native controls already present | Design decision |
|---|---|---|
| MIC | sc220Fader; sc220MonoLeftFader/RightFader; sc220Meter; inputTrim; stereoButton/dualMonoButton; noiseCleanButton/learnNoiseButton; voiceFxButton; sc220Mute | Source + mode + input trim + denoise and insert above fader. In Dual Mono show both independent controls; labels CH1/CH2 and clipping checks. |
| MUSIC | pcSourceBox; pcFader; pcMeter; duckAmount | Source selector and capture state; duck value and clear SC220 key label; no invented mute or solo control. |
| DSP | spectrumDisplay; presetBox; enhancerPowerButton; macroKnobs[0..4] | Real post-master spectrum above a single enhancer bay; Enhance, Smart Bass, Smart Treble, Vocal Body, Stereo Magic share baselines. |
| MASTER | outputBox; streamFader; streamMeter; streamMute; loudnessDisplay | Stream output explicit; fader and stereo meter always visible; LUFS-M/I and true peak distinguish measured loudness from gain. |
| MONITOR | monitorOutputBox; monitorPowerButton; monitorKnob; programMonitorButton/musicCueButton | Separate from stream gain and route; no implied signal routing; monitor mode labels stay explicit. |
| HEADER/FOOTER | goLiveButton; settings/min/max/close; status | Keep GO LIVE and current engine/routing state visible, diagnostics concise. Preserve tray and restart semantics. |

## Design tokens (proposed)
Background #10151A; panel #151B21; raised panel #1D252D; recessed #090D10; seam #303940; primary ink #E8EEF2; secondary #A7B3BD; cyan #35C4D8; signal green #3AC985; amber #E4B34B; alert red #E05B55. Typography: retain embedded Inter used by SC220, 10–11 px labels, 12–13 px controls, 15–18 px essential numeric displays. Use tabular numbers where available; 4/6/8/12 px rhythm, 26–30 px control rows, 2–4 px radii, one-pixel seams. Large hit regions where possible, compact visual marks. No color-only state, no automatic DSP changes.

## Depth system
Panel surfaces remain mostly matte. Recessed slot has dark left wall, directional low-contrast inset; rotary controls should have a coherent top-left light. Faders use straight body with two black vector shadows (near 32%, far 22%) and no blur, filter or bitmap. Actual index stays on native gain mapping. Do not add heavyweight live 3D or animated shadows.

## Implementation milestones
1. Current change: three cap assets, optical centering, software-backed GUI-only preview with genuine before fixtures and blank-image regression guard.
2. Consolidate the effective SC220 layout into a shared geometry contract consumed by both paint and resized, after auditing P3–P10 generator anchors. Avoid a new competing CMake rewrite layer. Tokenize typography, palette, seams and control geometry. Preserve engine and callbacks.
3. Implement channel strips as a coherent system; align meters and calibrated fader scales; verify all native coordinates and dual-mono widths. Preserve source selection and actual DSP/route labels.
4. Refine DSP bay, loudness and monitor bay, settings/popup surfaces and interaction states; validate keyboard focus, tooltip, disabled/muted/disconnected, high-DPI, long endpoint names and minimum viewport.
5. Native GUI-only renders of before/after at 1280x720 and 150% DPI plus alternate width and both input modes. Reject blank/monochrome output, overlaps and clipping. Inspect pixels, not just successful build. Full application integration and hardware validation remain separate.

Acceptance: no loss of existing controls or behavior, no fake telemetry in production, no change to gain law, DSP, engine or device lifecycle; no merge/release without approval. A concept drawing is not a native screenshot.

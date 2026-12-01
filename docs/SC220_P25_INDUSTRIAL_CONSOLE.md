# P25 Industrial Console — visual audit and implementation scope

Baseline: 8eed48dd5c591b843098014b423b1fc7f9d5c5fa (P25). Previous art branch 41ae1ab contains owner-directed straight white MIC, cobalt MUSIC and red MASTER caps; port only the visual assets and renderer, not the earlier P10 effective UI or engine. P25 retains six VST3 inserts, all native slot editors, separate power/menu, bundled sibling FX, session recovery and routing. No engine/DSP, callback, plugin state or release changes.

## Audit evidence and limitations
Source audit: P11/P12 place three independent inserts beside each input fader; P12 Dual Mono widths 35px. P13 repaints chassis and parent gain scale, with a fixed 18px endpoint inset that differs from native slider travel. Original rotary uses static accent arc and separate pointer, with flat facets. Existing P25 full build run 46356301099 succeeded, but no exact full-window screenshot was available in this review; source analysis is not pixel audit. Do not claim integrated layout validated from a component preview.

## Research and design direction
- ArSonMix ReverbSisGraphiteSkin.h at cc1e1b3: stationary lighting, radial normal profile, bevel/collar separation, cache, dynamic LED/pointer. Original AGPL implementation not copied; independently authored lightweight SVG here.
- Yamaha DM3 selected channel: dedicated insert on/off and channel processing overview, https://manual.yamaha.com/pa/mixers/dm3/rm/en-US/6346177931.html
- Allen & Heath SQ processing: selected channel context with accessible insert, https://support.allen-heath.com/hc/en-gb/articles/4402943261201-SQ-Working-with-Processing
- RME TotalMix input/playback/output separation: https://docs.rme-audio.com/aoxm/810-1c_totalmix_user_interface/
- SSL channel strip dedicated calibrated fader and controls: https://support.solidstatelogic.com/hc/en-gb/articles/6887173070877-SSL-Channel-Strip-2-Plug-in-User-Guide
- Cast shadow spatial cues: https://doi.org/10.1016/S1364-6613(98)01204-2

## Implemented first integrated surface batch
One final presentation boundary after P25 consumes the final generated UI; no older P5–P13 guards or VST layout transforms replaced. White/blue/red caps with straight silhouette and two offset black shadow paths. Calibrated tick positions use native Slider::getPositionOfValue; compact 35px dual mono uses both sides of the rail but omits crowded numeric tick labels (gain remains visible above). 54/60px labels fit within the native component rather than overflow rack controls. Track endpoints derive from actual travel. Rotary: independently authored Graphite Ice vector layers, no blur, cached Drawable, segmented active range plus continuous pointer, disabled attenuation. Consistent input identity markers and recessed FX rack surface. Six existing VST controls and all callbacks remain.

## Full console redesign direction
Preserve P25 routing and controls; never substitute a P10 conceptual screen. Actual P25 MIC: device/trim, stereo/dual mono, denoise/learn, three FX, meter/fader/mute; MUSIC: endpoint, auto-duck and three independent VST slots, meter/fader; Signature: post-master analyzer, preset, bypass and 5 controls; output: loudness, stream device/meter/fader/mute, independent monitor output/level and Program/Music Cue. Group by function, not nested cards. Keep independent slot name, bypass and menu hit regions. Use channel identity white/cobalt/red; cyan is active control, amber/red/green state has separate label. Matte graphite chassis, restrained seams, compact Inter 9–13px, coherent ring and numeric baselines.

Remaining: consolidate generated paint/layout geometry (avoid extra competing authority); inspect full-window P25 at 1180x720, 1280x720 and 150% scale, stereo/dual mono and long plugin names. Verify rack button focus, loaded/empty/bypass, disconnected and route error, no overlaps, real telemetry. Component preview does not exercise the full generated C++ app or VST interactions. User visual acceptance and full integration still required. No merge/release.

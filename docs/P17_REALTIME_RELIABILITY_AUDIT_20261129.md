# P17 — Realtime lifecycle and secondary output reliability audit

Baseline: 8ab2e5fe8386afbe255619a3b456bc56bce6f56d; main comparison at audit: 38 ahead / 0 behind. Scope: existing draft PR #14; no release or stable merge.

## Changes
- Fix two-atomic callback admission/quiescence ordering. Sequential consistency prevents the store-buffering outcome where callback and controller both miss the other's admission/suspend store. Keep existing timeout and refusal to destroy a live processor.
- Separate WASAPI selection mailbox from driver/render lock. Worker owns active endpoint state. UI publishes latest request under a short lock only; explicit disable clears stale endpoint state, and selection retries are throttled. Endpoint enumeration/resolution still uses Windows COM on the UI thread; this is not a blanket no-blocking GUI guarantee.
- Reduce per-sample host dry alignment overhead: direct stereo pointers, no modulus, no ring access for zero-latency inserts, exact wet/dry endpoints and finite fallback to aligned dry. Keep the 12 ms ramp and warm bypass, including latency alignment.
- Expand existing sibling host smoke test to 64/128/256 variable blocks, both channels, finite output and numerical dry identity after bypass settles. No separate full Windows build workflow.

## References
- https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html (artifact-free bypass, latency)
- https://docs.juce.com/master/classjuce_1_1AudioProcessor.html (variable block sizes)
- https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/API%2BDocumentation/Index.html (realtime lifecycle)

## Remaining risks / hardware gate
- Plugin swaps still temporarily silence the whole callback while control owns the rack; future per-slot publication needs a safe lifetime/latency design. C++ exceptions, native VST crash/hang, dynamic latency changes and ASIO driver failure recovery are not solved here.
- WASAPI COM device discovery, activation, shutdown and Windows scheduler behavior still require device stress testing; no claim of complete GUI nonblocking or zero extra CPU.
- No measured speedup until A/B profiling on Windows hardware. Warm bypass intentionally keeps VST DSP active.
- Preserve P14/P15 direct ASIO and independent broadcast semantics; verify GO LIVE, stream fader, dropout, disconnect/reconnect and 64/128/256 with all sibling plugins loaded. Confirm dry/wet behavior, actual device XRUN and physical round-trip latency, not only callback misses.
- AGPL/proprietary distribution review remains open. No stable/public release promotion.

# P22.1 — Bounded realtime telemetry workload (2026-11-30)

Baseline P21: `05aa7dd21ffd073d62fdda83e52717d5dd679303`. Staged separately while its native CI runs.

## Actual production path
The generated engine replaces the old ScopeTap FFT route with ProgrammeBandTelemetry::process on the protected post-limiter buffer. It runs 14 stereo biquads per frame, and the loudness integrator scans 800 histogram bins twice per accepted 100 ms hop. Both are read-only telemetry, not signal processing. True peak oversampling and K-weighting also remain synchronous.

## Implementation
- Band-major traversal keeps two filter states local per band across the block, preserving recurrence, per-band energy addition order, calibration, stereo and activity semantics. Cache attack/release and calibrated envelope coefficients for repeated callback sizes; invalidate on prepare/reset. Variable block sizes remain supported; lazy per-direction cache misses bound exp() calls to the old per-block maximum (15), rather than evaluating both directions on size change.
- Replace the two histogram scans with an incremental absolute total, binary search using the original float bin-edge comparison, and a reverse Fenwick tree query for the included loud-end suffix. O(log N) update/query instead of O(N) rescans, no subtractive cancellation, fixed storage, no allocation/lock. Floating summation order differs slightly; numerical regression is required.
- Add legacy linear-histogram reference comparisons across 44.1/48/96 kHz, changing programme energy, silence, reset and momentary/integrated readings. Extend analyzer audit to exercise the actual band telemetry, anti-phase stereo, repeated and variable block sizes and reset.

## Verification boundary
This commit is a P22.1 candidate, not a claim of measured CPU reduction or native build success. Existing CTest targets include both extended audits. Actual callback wall-clock and tail percentiles, meter accuracy under variable load, physical ASIO 64/128/256, and P21 native CI remain mandatory. Moving full analyzer/true peak/loudness work to a secondary worker needs explicit loss/discontinuity semantics and lifecycle verification; not introduced in this step. No audio routing, latency, DSP output, device, VST or GUI changes. No main merge or stable release.

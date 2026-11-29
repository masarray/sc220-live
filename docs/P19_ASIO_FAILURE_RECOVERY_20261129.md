# P19 — ASIO failure recovery (2026-11-29)
Baseline 708c44428f7c9ec88a0588a8c2d242f2f92f614d, P18 software PASS.

## Architecture
- Existing JUCE message thread owns device-manager mutations, matching AudioDeviceSelectorComponent and native ASIO reset/timer lifecycle. A 500 ms timer observes an atomic completed-callback heartbeat. DSP callback never invokes recovery or performs driver calls for the watchdog.
- Grace window 3 s minimum (or eight large callback periods), backoff up to 30 s, no restart on transient error with continuing callbacks. Manual restart uses the same policy. Defer while a callback is visibly in flight; not cancellation of an arbitrary hung native driver.
- Preserve chosen ASIO name, channel masks, sample rate and buffer. Explicit saved ASIO and retry do not request default fallback; reject unexpected device on lifecycle start. JUCE may negotiate supported rate/buffer; display actual values. Save desired route while disconnected.
- Explicit Audio Setup pauses watchdog and adopts resulting choice (including OFF/non-ASIO). No new DSP buffering, worker or forced termination. Existing FX instances remain loaded, secondary endpoints stay independent.
- References: https://raw.githubusercontent.com/juce-framework/JUCE/8.0.14/modules/juce_audio_devices/audio_io/juce_AudioDeviceManager.cpp ; https://github.com/juce-framework/JUCE/blob/8.0.14/modules/juce_audio_devices/native/juce_ASIO_windows.cpp ; https://docs.juce.com/master/classjuce_1_1AudioDeviceManager.html .

## Acceptance and limitations
Existing Windows source/effective generator, MSVC, CTest and sibling smoke; production watchdog policy tests in existing isolation audit. Physical: missing saved ASIO, unplug/replug while streaming, repeated failure, manual restart, explicit switch/OFF, settings, exit, verify no wrong route or added steady-state buffering. Native close/open on message thread can block if driver hangs; in-process recovery is not guaranteed for a permanently hung driver. Callback-in-flight check is defensive observation, not atomic cancellation of native driver callbacks. True process isolation requires separate architecture. No stable merge/release or hardware claim.

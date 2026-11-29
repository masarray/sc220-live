# P18 — PC Music continuity, lifecycle and bounded latency

Baseline P17 91f01d944efa7ecbfcac11764a3d149b070916f6. Design: native ASIO is primary; secondary PC WASAPI capture must never force a mixer restart or block the callback. Changes intentionally focus on this subsystem rather than a speculative whole-graph rewrite.

## Correctness and optimization
- Previous prepare/endpoint switch reset FIFO and resized backing memory while ASIO could read it. Single lock-free atomic admission/count gate protects reconfiguration; control closes admission and waits at most 250 ms for existing readers after stopping producer, and refuses reset if still occupied. Realtime readers perform bounded atomic operations and return silence only for PC Music when admission closes; status reads are protected too.
- Capture worker owns COM endpoint sessions. Failed open, packet read/release or event wait exits the session, releases resources, then retries every 1 second until stopped. Normal priority rather than highest; ASIO remains primary. Actual resolved endpoint is checked on each open, including system-default changes across reconnection; virtual cable capture refused even before broadcast selection.
- PC capture consumer discards stale FIFO data after discontinuity/reconnect and when buffered audio exceeds max(3 callbacks, 120 ms), returning toward max(1 callback, 50 ms). This is a bounded-lag best-effort tradeoff for music, not added voice/ASIO buffering. No producer-side read-index mutation.
- SRC consumes stateful bounded JUCE Lagrange input, carries unconsumed frames, resets on discontinuity. Release WASAPI packet before SRC; exact-rate direct path preserved. This fixes the packet-boundary loss/unsafe unbounded input pattern, not long-term adaptive clock drift.
- Reuse existing Windows isolation test target: verify actual gate admission, close/drain and 10,000 concurrent open/close cycles. No extra Windows workflow.

## Global reference
- https://learn.microsoft.com/en-us/windows/win32/coreaudio/recovering-from-an-invalid-device-error
- https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getnextpacketsize
- https://docs.juce.com/master/classjuce_1_1GenericInterpolator.html
- https://docs.juce.com/master/classjuce_1_1AudioIODeviceCallback.html
- https://learn.microsoft.com/en-us/windows/win32/api/mmdeviceapi/nn-mmdeviceapi-immnotificationclient

## Release gate and unresolved
Hardware required: ASIO 48 kHz 64/128/256; select PC endpoints while speaking; disable/re-enable physical PC playback; Windows default virtual cable must not recapture broadcast; verify 44.1/48/96 kHz PC capture, long-duration drift, packet discontinuity, WASAPI retry, GUI response and no ASIO dropout beyond baseline. Existing control-thread stopThread timeout and synchronous device enumeration remain; no guarantee of recovery from a permanently hung driver. Automatic default-device notification, adaptive drift controller, per-slot VST publication, hard ASIO recovery and physical benchmarks remain separate gated work. No stable release or merge.

## P18.1 — Worker-owned endpoint switching (29 November 2026)
P17 automated verification closed on integrated baseline `61f666f09293dd62562f7111a84ed2e08300c0ea`: [Windows build](https://github.com/masarray/sc220-live/actions/runs/46248233577) passed, 4/4 CTest, all three sibling VSTs each passed 36,616 numerical bypass sample checks at reported latency 0, ArSonKuPik dual-instance smoke passed. Hardware still outstanding.

Previously changing the PC Music source called stop/prepare/start synchronously from the GUI, even with no ASIO format change. Now validated requests update an endpoint generation under the existing short endpoint lock. The capture worker retires an obsolete COM session and discards obsolete packets, then opens the new requested endpoint. No FIFO reset, device manager restart, or ASIO buffer change during source selection. The existing retry wait is interrupted by a new selection. Selecting the same endpoint is a no-op. Direct virtual endpoint requests are rejected as well as resolved virtual devices.

Scope: COM enumeration/validation still synchronous before publishing selection, and worker polls its request generation at capture event/packet boundaries. This is not cancellation of a hung COM call. Physical device/default change notifications, adaptive clock drift, hard ASIO recovery and real hardware stress remain open. Source check guards the final selector generator against stop/prepare/start regression.

## P18.2 — Live default-follow and startup recovery
- Default-mode capture checks actual Windows console render endpoint ID every 500 ms on its existing worker. Explicitly chosen endpoints do not follow default. If default disappears/changes, retire session, advance epoch and re-open with existing virtual/primary output rejection. Chosen over a new COM notification callback/lifetime for this focused hardening; Microsoft documents explicit default stream switching and invalid-device recovery. No additional realtime thread or ASIO polling. A hung COM call can still delay the secondary worker.
- Capture starts its retry worker even if initial default is unavailable or virtual. The primary playback name is excluded at actual open; virtual-only broadcast can start even when PC default is a prohibited virtual cable. Native ASIO is not reconfigured. Existing GUI routing checks continue to reject unsafe explicit source selections.
- Production CaptureSessionEpoch rejects a late obsolete publication and is checked both before and after copying a PC Music block. FIFO discard remains consumer-owned, best-effort. The active endpoint identity is only published after successful Start and cleared on exit. Handle AUDCLNT_S_BUFFER_EMPTY as normal empty packet.
- Extend existing Windows BroadcastIsolationAudit with real epoch admission/late-publication checks (10,000 transitions) and source regression guard. No second build workflow.
- Remaining acceptance: actual device switching (including default -> virtual -> physical), endpoint removal/recovery, source list behavior and real ASIO/OBS streaming. Dynamic physical AUX monitor conflicts on Windows default change still require routing integration/fault drills; synchronous UI enumeration and hung-driver shutdown are not solved by this patch. Adaptive drift remains P21, not represented as fixed. No stable merge/release.
- References: https://learn.microsoft.com/en-us/windows/win32/coreaudio/stream-routing-implementation-considerations ; https://learn.microsoft.com/en-us/windows/win32/coreaudio/recovering-from-an-invalid-device-error ; https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getbuffer .

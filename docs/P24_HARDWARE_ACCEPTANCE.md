# P24 — physical acceptance of SC220 Live engineering preview
Do not confuse a CI pass with physical qualification. Record exact ZIP SHA256 (receipt), source commit, Windows version, CPU, SC220 driver version, OBS/TikTok version, device configuration, and date. Extract the whole archive; keep Plugins next to EXE. Lower headphone volume first. No public stable release or installer is authorized by this document.

## Diagnostics
Settings → Start hardware diagnostics. REC indicates capture; LOG indicates stopped data awaiting export. The message-thread watchdog samples approximately every 500 ms, up to 14,401 records (~2h); if full it stops without overwriting. Settings → Stop and save diagnostics writes a CSV only when you choose a location. Cancel/failure retains the data in memory; discard is explicit. Export before quitting. No audio recordings, file paths, device names or plugin blobs are captured. Trace metadata contains build commit; compare with package receipt. The heartbeat is a wrapping 32-bit completion counter, not processed sample count. The profile count and deadline misses count active measured callbacks. P95/P99 are cumulative session histogram upper bounds, not interval percentiles; restart device between A/B phases to reset. Segment by device_epoch, rate and block; the watchdog can be delayed so timestamp gaps are not proof of driver failure. Counters can reset with device/session lifecycle; never subtract across epochs. FX masks bits 0–2 Voice, 3–5 Music. No actual driver XRUN count or electrical roundtrip latency is recorded.

## Acceptance matrix (record each PASS/FAIL/NOT RUN and evidence)
| ID | Scenario | Required result |
|---|---|---|
| H01 | Fresh extract, select SC220 native ASIO, 48k/256 | Native headphone post-FX, GO LIVE OFF; no unintended Windows fallback |
| H02 | 48k/256, 128, 64 if driver supports; repeat 5 min per supported setting, restart for each A/B | Compare FX bypass vs enabled and Broadcast OFF vs ON separately, zero newly introduced measured deadline misses or audible cracks; record p95/p99/max/count |
| H03 | Select VB-CABLE Input; OBS receives CABLE Output, no duplicate sources | GO LIVE toggles only audience; STREAM gain -30/0 dB affects audience not performer; post-FX matching program |
| H04 | Disable/re-enable VB-CABLE while playing | ASIO continuous, unchanged sample rate/buffer, broadcast recovers; document secondary under/overflows separately |
| H05 | PC source OFF, different render endpoints, unsafe virtual cable, hot switch | No recursive feedback, source changes do not restart ASIO, PC capture recovers, music cue contains music only |
| H06 | Native ASIO driver disconnect/reconnect and explicit settings change | Exact desired driver recovered; no unintended fallback; record time and heartbeat |
| H07 | All six inserts: load, open editor, independent bypass, replace, remove | Existing UI, approved fader, no mixer-wide mute; use internal and trusted external VST3; verify EQ WebView2 |
| H08 | Configure distinctive macro/FX states and empty slots, exit normally, reopen; remove external plugin temporarily, retry | Signature Voice/Music, routing, slot state, bypass and empty restore; missing retained; GO LIVE stays OFF |
| H09 | 60 min continuous realistic voice/music with OBS and all normal FX | No newly introduced callback deadline misses, audible cracks, stalled ASIO or growing secondary queue; record CSV plus OBS/listening observations |
| H10 | 1180×720 and normal display, high DPI, tray, mini controller | No collisions, clipped controls or hidden FX/editor; attach screenshots |
| H11 | Source/licence review | AGPL host grant scope, sibling distribution if included, JUCE/ASIO rights documented; stable release blocked until resolved |

Run H01 before lower buffers. If the hardware cannot support 64 frames, record NOT SUPPORTED rather than forcing it. Proposed performance acceptance: P99 <= 70% of callback deadline in normal sustained load, zero newly introduced deadline misses; record exceptions with baseline comparison, not a universal guarantee. Electrical latency requires hardware loopback measurement; no zero-latency marketing claim. A missing measurement is NOT RUN, never PASS.

Physical gates remain open in issues #16 and #17. CI validates package contents/CRC/hash and smoke tests, not actual audio or GUI. This ZIP is a portable preview, not a qualified installer.

## Offline diagnostic summary (optional, Python 3)
From the extracted preview folder: `python analyze_sc220_trace.py SC220-hardware-YYYYMMDD-HHMMSS.csv --output review.json`. The parser validates the versioned numeric schema, finite fields and monotonic timestamps; splits by device epoch / rate / block / active route / FX masks; reports cumulative P99, counter deltas, resets and sampling gaps. It refuses to treat an interval with no measured callbacks as performance evidence. It never sets physical_qualified=true. Inspect raw CSV around transitions and record listening/OBS tests manually. Native Windows CI also runs synthetic negative/positive ZIP and trace regression cases.

## P25 regression extension
On a clean session temporarily remove one bundled FX before startup; confirm MISSING FX persists across orderly exit, restore the original verified bundle and Retry saved effect; verify the factory identity resolves and deliberately removed slots stay empty. With AUX and PC Audio active, force a reconnect to the same actual IMMDevice ID; the already claimed native endpoint remains active and the conflicting secondary worker retries without opening the same ID. Explicit user selection retains existing monitor-wins policy. Do not infer physical success from the interlock unit test. Analyzer now reports observed positive deadline increments separately from unknown reset/epoch intervals and transitions. No driver XRUN or physical PASS is inferred.

P25 routing and latency: with a physical AUX endpoint independent of PC source, verify MUSIC CUE responds to ducking exactly like the PC music lane in Program; no voice is added to cue. Test a trusted nonzero-latency VST3 in a single slot at fixed buffer and compare bypass/enable; change its lookahead if supported and observe temporary aligned-dry fallback, latency label and resumed processing. Large latency above 8192 is rejected (dry). Dynamic vendor restart behavior and audible transitions are NOT proven by the synthetic fixture. Avoid latency-inducing effects in singer monitoring.

When latency changes while FX is active, aligned dry remains selected through at least the new reported delay of fresh processed frames before the 12 ms wet ramp. The test fixture also covers recovery from rejected latency while active. Vendor-specific tails, native reactivation and physical audibility remain manual gates.

## Host-only FOSS transition QA
The host-only package deliberately contains no VST3 or VB-CABLE driver. H01–H06 can be exercised without bundled plugins; H07–H09 with FX require independently installed compatible plugins under their own terms. Record the actual host ZIP SHA and plugin versions/hashes separately. Missing plugin bypass is not equivalent to full enhancer functionality. No public distribution is cleared.

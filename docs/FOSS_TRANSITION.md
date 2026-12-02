# SC220 Live FOSS transition
Baseline: 4b1466dd967e8c4d00ab839286a11aa473377640. Owner requested genuinely free open source. Proposed project license: AGPL-3.0-only (see LICENSES/AGPL-3.0-only.txt). Do not remove copyright or third-party notices. Historical LICENSE names both MasArray and Recording Tech; confirm all rights holders and the provenance of the compiled ASK-P-derived UI artwork before replacing it. JUCE 8 offers AGPLv3; Reverb-SIS is AGPL-3.0-only; ASIO/SDK, VST3 SDK and font notices must be checked against exact pinned versions.

## Changes
- Remove tracked private ASK-P gitlink, .gitmodules, obsolete authority lock and unused proprietary DSP snapshot from the candidate tree. Existing history is not erased.
- Remove payment/activation client, panel and key from candidate. The remaining LicenseManager facade is stateless and always permits host editing. Preserve the P12 generated UI cleanup and tray reliability. No changes to third-party plugin licensing or audio processing.
- Replace one-click build with public CMake path; block historical proprietary release contract. Retain historical docs/scripts for audit provenance unless explicitly retired; they are not current build instructions.
- Read-only CI token; no auto-publish and receipt only. Existing pinned plugin smoke qualification is retained, not permission to redistribute.
- Add redacted credential scanning. Baseline 4a446e3: CI reported 398 tracked files and 1,577 reachable Git blobs with zero pattern findings. This is a limited high-confidence pattern scan, not complete secret clearance.

## Remaining gates
1. Review GitHub secret scanning alerts and repository/environment/deploy credentials in Settings. Connector cannot access or revoke these. Rotate any exposed credential before history cleanup. Keep normal ephemeral CI tokens, public verification keys and checksums distinct from private secrets.
2. Full-fetch reachable blob scan passed for 4a446e3 (see evidence below). Independently inspect branches/tags, forks, PRs, logs and release assets; review scanner coverage. Never print actual secrets. Rewrite history only with explicit coordination and confirmed leak scope; clones cannot be remotely erased.
3. Authorize AGPL release of all first-party code and assets, preserve copyright. Verify rights for Recording Tech logos and source-derived UI; replace only materials lacking permission. ArSonKuPik VST3 is separately marked proprietary; exclude it from FOSS distribution unless rights/source are resolved, or provide a separately licensed FOSS replacement. Keep optional external plugin support. Verify exact source for other bundled VST3s and all notices.
4. Native Windows Release and 6/6 CTest passed for 4a446e3. GUI visual parity and hardware validation on the transition candidate remain pending. Do not inherit old qualification as evidence for changed sources. Publish source and matching build instructions with any binary once clearance is documented. Do not rewrite main or publish artifacts from this cleanup candidate automatically.

## Qualification evidence and release containment
- [Reachable blob audit](https://github.com/masarray/sc220-live/actions/runs/46802712901): 398 tracked files / 1,577 reachable blobs / zero pattern findings.
- [Windows Release and CTest](https://github.com/masarray/sc220-live/actions/runs/46802712827): 6/6 PASS, four external VST3 smoke tests and package receipt only. Receipt is not a downloadable binary.
- Historical direct package, installer, approval, release, publish and private hardware-preview entrypoints fail closed before side effects; historical implementation remains for review. The public CMake host build remains available. The local QA entrypoint is updated to use the current CI source checks, all eight build targets and CTest; it no longer invokes removed proprietary audits or private sync scripts. Local Windows execution is pending.
- Root LICENSE remains proprietary pending all applicable rights. No authorization to relicense other owners' work, publish binaries or rewrite history is implied.

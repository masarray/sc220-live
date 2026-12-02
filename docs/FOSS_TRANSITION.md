# SC220 Live FOSS transition
Baseline: 4b1466dd967e8c4d00ab839286a11aa473377640. Owner requested genuinely free open source. Project license selected: AGPL-3.0-only (root LICENSE). Owner explicitly authorized AGPLv3 for all SC220 project-owned material on 2026-12-02; see COPYRIGHT.md. Preserve Recording Tech attribution and any independent third-party rights. JUCE 8 offers AGPLv3; Reverb-SIS is AGPL-3.0-only; ASIO/SDK, VST3 SDK and font notices must be checked against exact pinned versions.

## Changes
- Remove tracked private ASK-P gitlink, .gitmodules, obsolete authority lock and unused proprietary DSP snapshot from the candidate tree. Existing history is not erased.
- Remove payment/activation client, panel and key from candidate. The remaining LicenseManager facade is stateless and always permits host editing. Preserve the P12 generated UI cleanup and tray reliability. No changes to third-party plugin licensing or audio processing.
- Replace one-click build with public CMake path; block historical proprietary release contract. Retain historical docs/scripts for audit provenance unless explicitly retired; they are not current build instructions.
- Read-only CI token; default host qualification requires no external VST3 binaries. Explicit manual compatibility runs retain pinned external plugin smoke and receipt only, not permission to redistribute.
- Add redacted credential scanning. Baseline 4a446e3: CI reported 398 tracked files and 1,577 reachable Git blobs with zero pattern findings. This is a limited high-confidence pattern scan, not complete secret clearance.

## Remaining gates
1. Review GitHub secret scanning alerts and repository/environment/deploy credentials in Settings. Connector cannot access or revoke these. Rotate any exposed credential before history cleanup. Keep normal ephemeral CI tokens, public verification keys and checksums distinct from private secrets.
2. Full-fetch reachable blob scan passed for 4a446e3 (see evidence below). Independently inspect branches/tags, forks, PRs, logs and release assets; review scanner coverage. Never print actual secrets. Rewrite history only with explicit coordination and confirmed leak scope; clones cannot be remotely erased.
3. Owner authorization received on 2026-12-02 for all project-owned code and assets. Preserve attribution; no independent trademark or third-party rights are inferred. ArSonKuPik VST3 is separately marked proprietary; exclude it from FOSS distribution unless rights/source are resolved, or provide a separately licensed FOSS replacement. Keep optional external plugin support. Verify exact source for other bundled VST3s and all notices.
4. Native Windows Release and 6/6 CTest passed for 4a446e3. GUI visual parity and hardware validation on the transition candidate remain pending. Do not inherit old qualification as evidence for changed sources. Publish source and matching build instructions with any binary once clearance is documented. Do not rewrite main or publish artifacts from this cleanup candidate automatically.

## Qualification evidence and release containment
- [Reachable blob audit](https://github.com/masarray/sc220-live/actions/runs/46802712901): 398 tracked files / 1,577 reachable blobs / zero pattern findings.
- [Windows Release and CTest](https://github.com/masarray/sc220-live/actions/runs/46802712827): 6/6 PASS, four external VST3 smoke tests and package receipt only. Receipt is not a downloadable binary.
- Historical direct package, installer, approval, release, publish and private hardware-preview entrypoints fail closed before side effects; historical implementation remains for review. The public CMake host build remains available. The local QA entrypoint is updated to use the current CI source checks, all eight build targets and CTest; it no longer invokes removed proprietary audits or private sync scripts. Local Windows execution is pending.
- Root LICENSE contains AGPL-3.0-only with COPYRIGHT.md recording the limited grant and outstanding rights. Owner authorized SC220 FOSS release preparation; no authorization to relicense other owners' work or rewrite history is implied.

P0 evidence and administrator checklist: [FOSS_P0_RIGHTS_SECURITY.md](FOSS_P0_RIGHTS_SECURITY.md).

P1: exact JUCE/ASIO/VST3 license evidence, local host-only packaging and native GUI regression recipe added; see docs/FOSS_P1_PROVENANCE.md. P0 native qualification at 4d0ce64 passed 7/7 CTest.

2026-12-02 release candidate delivery: [FOSS_RELEASE_CANDIDATE.md](FOSS_RELEASE_CANDIDATE.md) supersedes the previous receipt-only host policy. External compatibility remains receipt-only.

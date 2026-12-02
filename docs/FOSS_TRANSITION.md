# SC220 Live FOSS transition
Baseline: 4b1466dd967e8c4d00ab839286a11aa473377640. Owner requested genuinely free open source. Proposed project license: AGPL-3.0-only (see LICENSES/AGPL-3.0-only.txt). Do not remove copyright or third-party notices. Historical LICENSE names both MasArray and Recording Tech; confirm all rights holders and the provenance of the compiled ASK-P-derived UI artwork before replacing it. JUCE 8 offers AGPLv3; Reverb-SIS is AGPL-3.0-only; ASIO/SDK, VST3 SDK and font notices must be checked against exact pinned versions.

## Changes
- Remove tracked private ASK-P gitlink, .gitmodules, obsolete authority lock and unused proprietary DSP snapshot from the candidate tree. Existing history is not erased.
- Remove payment/activation client, panel and key from candidate. The remaining LicenseManager facade is stateless and always permits host editing. Preserve the P12 generated UI cleanup and tray reliability. No changes to third-party plugin licensing or audio processing.
- Replace one-click build with public CMake path; block historical proprietary release contract. Retain historical docs/scripts for audit provenance unless explicitly retired; they are not current build instructions.
- Read-only CI token; no auto-publish and receipt only. Existing pinned plugin smoke qualification is retained, not permission to redistribute.
- Add redacted credential scanning. No high-confidence match in initial targeted inspection; this is not a full-history clearance.

## Remaining gates
1. Review GitHub secret scanning alerts and repository/environment/deploy credentials in Settings. Connector cannot access or revoke these. Rotate any exposed credential before history cleanup. Keep normal ephemeral CI tokens, public verification keys and checksums distinct from private secrets.
2. Run full-history scan on a full clone and inspect branches/tags, forks, PRs, logs and release assets. Never print actual secrets. Rewrite history only with explicit coordination and confirmed leak scope; clones cannot be remotely erased.
3. Authorize AGPL release of all first-party code and assets, preserve copyright. Verify rights for Recording Tech logos and source-derived UI; replace only materials lacking permission. ArSonKuPik VST3 is separately marked proprietary; exclude it from FOSS distribution unless rights/source are resolved, or provide a separately licensed FOSS replacement. Keep optional external plugin support. Verify exact source for other bundled VST3s and all notices.
4. Full native rebuild and CTest, GUI visual parity and hardware validation. Do not inherit old qualification as evidence for changed sources. Publish source and matching build instructions with any binary once clearance is documented. Do not rewrite main or publish artifacts from this cleanup candidate automatically.

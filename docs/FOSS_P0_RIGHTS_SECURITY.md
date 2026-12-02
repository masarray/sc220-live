# P0 rights and security closure record

## Rights / distribution
- Owner instruction: transition SC220 Live to genuine FOSS, execute P0. Selected AGPL-3.0-only; root license text and historical copyright retained. Grant limited to rights the authorizing owner controls (COPYRIGHT.md).
- Unresolved: independent/joint rights of Recording Tech; rights to recording_tech_logo.png, sc220_mkii_device_alpha.png, ASK-P-derived artwork, third_party/sonkupik-sphere-v0.10.4 and any inherited jointly owned source. Do not infer ownership from administrator permission. Confirm rights or replace disputed materials before release.
- ArSonKuPik: public distribution repo masarray/vst-enhancer LICENSE.txt explicitly proprietary, separate native source repository remains private. Public masarray/ArSonkuPik MIT source is a Chrome extension, not the matching VST3. No source extraction, visibility change, relicensing or redistribution of commercial plugin. Host works with missing-plugin dry fallback; full Smart Enhancer processing requires independently installed compatible VST3. Default CI uses in-tree host fixture; manual vendor smoke remains separate.
- No public release or merge is authorized by this record. Exact JUCE, ASIO, VST3, fonts and sibling source/asset notices remain separate distribution gates.

## Security
Baseline 0e7e95f: 399 tracked files / 1,594 reachable blobs, zero matches to the limited patterns. Expanded scanner checks full fetched reachable blobs, commit and tag objects and additional high-confidence token formats, without printing values or matching paths. No history rewrite without a confirmed exposure and owner approval.

Repository metadata: PUBLIC, zero forks reported at inspection (not proof of zero clones). Connector does not expose sensitive Settings or secret-scanning APIs. Absence of security_and_analysis metadata is not evidence of disabled scanning or no alerts.

Owner/admin review required:
- https://github.com/masarray/sc220-live/security/secret-scanning — inspect alerts including resolved; rotate/revoke any actual leaked credential at issuer first.
- https://github.com/masarray/sc220-live/settings/security_analysis — confirm secret scanning and push protection, enable available protections.
- https://github.com/masarray/sc220-live/settings/secrets/actions — inventory repository and environment secrets by name, remove only confirmed unused SC220 commercial credentials; do not copy values. Review Dependabot/Codespaces secrets and environments as applicable.
- https://github.com/masarray/sc220-live/settings/keys — review deploy keys, revoke obsolete keys only after dependency check.
- Review historical workflow logs/artifacts, PR text, release assets, external mirrors and credential provider logs. A clean Git scan is not universal clearance. GitHub's ephemeral GITHUB_TOKEN is not a committed credential; keep least-privilege read-only permissions.

Record only scope, date, result and redacted remediation evidence. Do not post raw secrets or sensitive identifiers in public issues.

P0 native host Windows qualification: 7/7 CTest PASS at 4d0ce64, external compatibility steps skipped (https://github.com/masarray/sc220-live/actions/runs/46811625477). This does not resolve rights or administrator checks.

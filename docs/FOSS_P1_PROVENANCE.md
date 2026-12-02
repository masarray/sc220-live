# P1 dependency and delivery record

## Exact upstream evidence
JUCE tag 8.0.14 resolves to commit 2cdfca8feb300fb424002ba2c2751569e5bacb64. The source build uses that tag; the portable QA packager verifies the resolved Git commit rather than trusting a version label. No local arbitrary JUCE override is accepted by this packager.
- JUCE LICENSE.md, blob c8a384e8c70dd5dbef64f5b476f64a9896a04871: modules dual licensed AGPLv3/commercial. Use AGPLv3. Full upstream dependency list retained in LICENSES/JUCE-8.0.14.md.
- ASIO LICENSE.txt, blob 84abc282f0b24f827304825dc150e01b0d16f497: proprietary or GPLv3; choose GPLv3 for the FOSS route. GPLv3 section 13 and AGPLv3 section 13 allow combined work under their respective terms. Full GPL text and SDK notice retained. No Steinberg trademark permission inferred.
- VST3 SDK LICENSE.txt, blob 6598b81c885ef3638ef607b526098b0ab92b0e9a: MIT, exact upstream text retained.
- Plus Jakarta Sans and Inter: local OFL notices are present (assets/fonts/OFL.txt and INTER_LICENSE.txt). Lucide ISC notice present. Exact font binaries and UI artwork provenance still require verification; no inferred rights from filenames.
- Reverb-SIS renderer provenance in THIRD_PARTY_NOTICES.md. Recording Tech branding, ASK-P UI/artwork and possible joint source rights remain unresolved. No release clearance claimed.

## Host-only engineering package
Default Windows CI creates a strict allowlist ZIP from the unmodified Release executable after CTest. It contains no external plugin, driver, installer, debug symbol or credentials. It includes license notices, source SHA and exact JUCE source reference, hardware-test guidance and trace analyzer. Only the hash/member receipt is uploaded because rights clearance is pending. Local owner-only engineering package can be generated with the documented command; do not redistribute. The recipe is not yet a public corresponding-source compliance release (complete corresponding source and rights must be cleared first).

## Native GUI gate
Reuse the previous P25 offline capture harness from 3283f45. After package verification, inject only the generated QA application translation unit and rebuild SC220Live. Six actual component captures at stereo/dual mono 960x540, 1280x720, 1600x900; bounds and nonblank checks. No devices or plugins initialized. QA executable never packaged or uploaded. Images are not uploaded while rights remain unresolved; hashes and capture metadata only. Physical H01–H10, high-DPI display, external FX and subjective visual acceptance remain NOT RUN.

## Integration
Keep PR #19 stacked on #18 pending rights and security admin clearance. At P0 HEAD 4d0ce64, candidate was 92 commits ahead / 0 behind main. Do not merge/release automatically; reconcile HEAD and ancestry again before authorized integration.

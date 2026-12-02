# SC220 Live v0.1.3 — FOSS release candidate

Owner authorization recorded 2026-12-02: AGPL-3.0-only for all project-owned SC220 code and assets; prioritize SC220 release before separate ASK-P VST work. See COPYRIGHT.md for scope; preserve third-party licenses and trademarks.

## Scope
- Windows x64 portable host, P25 industrial console, ASIO/WASAPI mixer, routing, monitoring/broadcast and six VST3 insert slots.
- No purchase, activation, expiry or machine fingerprint.
- No bundled proprietary ArSonKuPik, sibling VST3, VB-CABLE driver or installer. Independently installed compatible plugins remain supported. Missing-plugin dry fallback is not full Smart Enhancer DSP.
- Engineering release candidate, not hardware-qualified stable release. H01–H10 and subjective visual/interaction acceptance remain separate.

## Embedded font audit
Actual TTF name records (copyright, version and license fields) verified against local OFL notices:
- Inter Regular b7aaca8de1fe458399e17311d35d543a1fa2f984; Medium 458cd0601d28013d3817481aa2839c9bbb5ded70; SemiBold 47f8ab1d68144fc004b310d65d95180d502b449b. Copyright 2016 The Inter Project Authors, 4.001 (git-9221beed3), OFL 1.1.
- Plus Jakarta Sans Regular a68ad8d68c2e9c7467227f234771a25a705c0a04; SemiBold e675450ffffa1d0484f8c539e788f571eb2aecb5. Copyright 2020 The Plus Jakarta Sans Project Authors, 2.071 (gftools 0.9.30), OFL 1.1.
- These are exact Git blobs and embedded declarations, not an independently established upstream download chain.

## Download and source
The Windows CI uploads one host-only candidate artifact only after source/history audits, Release build, all CTest, host ZIP verification, source archive verification and native GUI capture pass.
The artifact contains SC220-Live-host-QA.zip (unmodified binary), SC220-host-receipt.json, SC220-source.zip (exact SC220 tracked tree), JUCE-source.zip (exact JUCE 8.0.14 tree), SOURCE-INFO.json and SHA256SUMS.txt. The two source archives retain all tracked sources, build scripts and applicable notices using byte-exact Git blobs (no checkout EOL/export conversion). They exclude Git history, local configuration and untracked files.
To rebuild, extract both source archives into separate directories, then from the SC220 tree:
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DJUCE_SOURCE_DIR=C:/path/to/extracted/JUCE" "-DSC220_BUILD_COMMIT=<exact SC220 SHA from SOURCE-INFO.json>"
cmake --build build --config Release --target SC220Live --parallel 3
```
The Windows SDK/toolchain is an external system build prerequisite. Verify SHA256SUMS.txt before use. Do not run the GUI capture-injected QA executable; it is never uploaded.

## Release procedure
Only promote the exact qualified artifact (binary AND both source archives, notices and checksums) to a new explicitly labeled prerelease after reviewing exact SHA, GUI evidence and administrator security alerts. Do not reuse historical proprietary installers or legacy automatic publication commands. Do not claim physical acceptance or bundled plugin support. Actual stable release requires hardware acceptance. If any independent third-party rights concern is identified, resolve it before distributing affected material. GitHub Settings administration is not verified by the source scan.

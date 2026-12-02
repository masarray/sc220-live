# SC220 Live — AGPL-3.0-only

Native Windows ASIO/WASAPI audio mixer for microphone, PC music, broadcast and monitor. This transition candidate preserves the P25 industrial console, six VST3 insert slots, routing, meters and safety processing.

## Build from public source

Windows 10/11 x64, Git, CMake, Visual Studio 2022 Desktop C++/Windows SDK, and network access to public JUCE 8.0.14. No private submodule, personal access token, payment service or activation is needed to build the host.

```powershell
git clone https://github.com/masarray/sc220-live.git
cd sc220-live
git switch cleanup/sc220-public-foss-transition
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SC220Live
```

Or use build-sc220-windows.bat. Set SC220_BUILD_COMMIT to the exact source SHA for provenance. The host is free-only, without time limits or machine identification. Audio and creative controls remain available without activation.

External VST3s retain their own terms. The existing Smart Enhancer facade expects ArSonKuPik v0.5.26 when installed separately; absent plugins use the existing missing-plugin/dry fallback. ArSonKuPik is **not established as FOSS**. Do not redistribute it in an open-source release without a valid grant and corresponding source where required.

## License transition and security

See [FOSS transition](docs/FOSS_TRANSITION.md) and [third-party notices](THIRD_PARTY_NOTICES.md). The owner authorized AGPL-3.0-only for all project-owned SC220 code and assets on 2026-12-02. See [copyright and license scope](COPYRIGHT.md). Independent third-party rights and trademark terms are preserved.

Existing public releases are historical and do not contain this GUI. Default CI builds and tests the host with an in-tree VST3 fixture, without downloading external plugins. Explicit manual compatibility CI can test legacy external binaries and retains receipts only. The default host-only candidate includes matching source archives, notices and checksums after CI qualification. Do not commit credentials, signing keys, logs with personal data, or build packages.

Historical packaging, installer, release approval and publication commands are intentionally disabled on this branch. The current CI recipe is the qualification authority; Run the current local host QA with `powershell -NoProfile -File scripts/run-sc220-local-qa.ps1`; this mirrors CI source gates and CTest without bundling external VST3s. Build the host locally with the CMake commands above. Distribute only the qualified host-only candidate together with its exact corresponding source and notices; no proprietary plugin/driver bundles.

## Local host-only field package

Run `powershell -NoProfile -File scripts/build-sc220-host-field.ps1` on Windows from a clean candidate checkout. It builds and runs CTest, then produces a SHA-bound ZIP and receipt in dist/ without external plugins. Default CI validates the same package and corresponding source, and uploads the host-only release candidate after automated qualification; physical validation is separate. See docs/FOSS_P1_PROVENANCE.md.

See [release candidate delivery](docs/FOSS_RELEASE_CANDIDATE.md) for the exact release scope and verification steps.

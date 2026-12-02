# SC220 Live — AGPL-3.0-only

Native Windows ASIO/WASAPI audio mixer for microphone, PC music, broadcast and monitor. Free and open source: no purchase, activation, expiry or machine identification.

**Stable release v0.1.3 (2 December 2026)** · [Official download](https://sc220.pages.dev/download/) · [Smart Installer for Windows x64](https://github.com/masarray/sc220-download/releases/download/v0.1.3/SC220-Live-v0.1.3-Setup-win-x64.exe) · [Release assets, corresponding source and checksums](https://github.com/masarray/sc220-download/releases/tag/v0.1.3)

![SC220 Live v0.1.3 — P25 native console, stereo input mode](docs/screenshots/sc220-v0.1.3-stereo.webp)

*Actual native offline GUI capture from the released host source `e6a864c`, [Windows qualification #46822944536](https://github.com/masarray/sc220-live/actions/runs/46822944536). No live audio or external plugins loaded in this capture. [Dual Mono mode](docs/screenshots/sc220-v0.1.3-dual-mono.webp).*

## Capabilities

- Compact P25 industrial console with independent microphone and PC music faders, stereo / dual-mono input modes, six serial VST3 insert slots, meters, auto-ducking, and session recovery.
- ASIO/WASAPI device support, broadcast output and independent AUX monitoring (Program / Music Cue).
- Official smart installer includes separately licensed AGPL ArSonEQ, ArSonComp and ArSonVerb, verified Microsoft VC++ x64 runtime and optional standard VB-Audio VB-CABLE donationware.
- Smart Enhancer requires separately installed compatible ArSonKuPik v0.5.26; the proprietary plugin is not bundled. Missing plugin uses the existing dry fallback.
- Windows build, 7/7 CTest, native GUI captures and owner-reported physical host test; installer CI verifies clean installation, three sibling VST3 smoke tests before/after installation, installed payload hashes and uninstall. Physical installer upgrade, optional driver installation and plugin-editor field acceptance remain separate.

## Build from public source

Windows 10/11 x64, Git, CMake, Visual Studio 2022 Desktop C++/Windows SDK, and network access to public JUCE 8.0.14. No private submodule, personal access token, payment service or activation is needed.

```powershell
git clone https://github.com/masarray/sc220-live.git
cd sc220-live
git switch main
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target SC220Live
```

For exact release reproduction use `git checkout e6a864c0287239e6149f90f31b2f074776762c63` or the corresponding source archives from the official release. Set `SC220_BUILD_COMMIT` to the exact checkout SHA. Or use `build-sc220-windows.bat`.

## License and qualification

See [copyright and license scope](COPYRIGHT.md), [FOSS transition](docs/FOSS_TRANSITION.md) and [third-party notices](THIRD_PARTY_NOTICES.md). Owner-authorized AGPL-3.0-only applies to project-owned SC220 code and assets; independent third-party licenses and trademarks remain in force.

Default CI builds the host with an in-tree VST3 fixture, without external binaries. Explicit manual external compatibility tests retain receipts only. Legacy proprietary release/installer commands remain disabled. The replacement smart installer recipe is maintained in [sc220-download](https://github.com/masarray/sc220-download/tree/main/installer-foss) with pinned sibling provenance, corresponding source and checksums.

Run `powershell -NoProfile -File scripts/run-sc220-local-qa.ps1` for local host QA or `powershell -NoProfile -File scripts/build-sc220-host-field.ps1` for a clean host-only engineering package. Do not commit credentials, signing keys, logs containing personal data or build packages.

[Host qualification](https://github.com/masarray/sc220-live/actions/runs/46822944536) · [Installer qualification](https://github.com/masarray/sc220-download/actions/runs/46827161520) · [Production release gate](https://github.com/masarray/sc220-download/actions/runs/46839254270) · [Host-only source archive procedure](docs/FOSS_RELEASE_CANDIDATE.md).

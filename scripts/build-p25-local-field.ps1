# P25 local-only field package; exact source and build steps from successful CI.
# Do not distribute the resulting binary before rights are documented.
param(
    [Parameter(Mandatory=$true)][string]$Repository,
    [Parameter(Mandatory=$true)][string]$Worktree
)
$ErrorActionPreference = 'Stop'
$expected = '4b1466dd967e8c4d00ab839286a11aa473377640'
if ($env:OS -ne 'Windows_NT') { throw 'Windows x64 workstation required.' }
if (-not [Environment]::Is64BitOperatingSystem) { throw 'Windows x64 required.' }
foreach ($tool in @('git','cmake','ctest','python')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Missing prerequisite: $tool" }
}
$repo = (Resolve-Path -LiteralPath $Repository).Path
$target = [IO.Path]::GetFullPath($Worktree)
if (Test-Path -LiteralPath $target) { throw 'Use a new, unused worktree path. Existing files will not be overwritten.' }
& git -C $repo cat-file -e "$expected^{commit}"
if ($LASTEXITCODE -ne 0) { throw 'Candidate not present locally. Fetch origin ui/sc220-p25-industrial-console first.' }
& git -C $repo worktree add --detach $target $expected
if ($LASTEXITCODE -ne 0) { throw 'Could not create detached qualification worktree.' }
Push-Location -LiteralPath $target
try {
    Write-Host 'LOCAL FIELD TEST ONLY - no publication and no installer.'
    Write-Host 'Verify immutable production checkout' -ForegroundColor Cyan
    if ((git rev-parse HEAD).Trim() -cne '4b1466dd967e8c4d00ab839286a11aa473377640') { throw 'Source SHA mismatch' }

    Write-Host 'Source safety and effective generated engine' -ForegroundColor Cyan
    python qa/audit_sc220_asio_vst3.py
    if ($LASTEXITCODE -ne 0) { throw "Public realtime source audit failed" }
    cmake -P qa/verify_effective_cmake_pipeline.cmake
    if ($LASTEXITCODE -ne 0) { throw "CMake generator contract failed" }
    python qa/test_p24_qualification.py
    if ($LASTEXITCODE -ne 0) { throw "P24 offline qualification regression failed" }

    Write-Host 'Configure Windows x64 (public source, no secrets)' -ForegroundColor Cyan
    cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DSC220_BUILD_COMMIT=4b1466dd967e8c4d00ab839286a11aa473377640"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

    Write-Host 'Compile SC220 Live and independent QA' -ForegroundColor Cyan
    cmake --build build --config Release --target SC220Live SC220LoudnessAudit SC220ProgrammeAnalyzerAudit SC220PleasantPresenceAudit SC220BundledVstSmoke SC220BroadcastIsolationAudit SC220RealtimeTelemetryAudit SC220HardwareTraceAudit --parallel 3
    if ($LASTEXITCODE -ne 0) { throw "Windows Release compilation failed" }

    Write-Host 'Run CTest' -ForegroundColor Cyan
    ctest --test-dir build -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "Windows QA failed" }

    Write-Host 'Verify official ArSonKuPik VST3 SHA-256 and stage app' -ForegroundColor Cyan
    $ErrorActionPreference="Stop"
    $url="https://github.com/masarray/vst-enhancer/releases/download/v0.5.26/ArSonKuPik-v0.5.26-Windows-x64-VST3.zip"
    $expected="e53287c871166bcdc945b4962d7a38b5c93ad6cb0c0fa0bdd02fa42ff47cd5b6"
    Invoke-WebRequest -Uri $url -OutFile "arsonkupik-vst3.zip" -MaximumRedirection 5
    $actual=(Get-FileHash "arsonkupik-vst3.zip" -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -cne $expected) { throw "OFFICIAL VST3 SHA256 MISMATCH: $actual" }
    Expand-Archive -Path "arsonkupik-vst3.zip" -DestinationPath "vst-archive" -Force
    $bundle=Get-ChildItem -Path "vst-archive" -Filter "*.vst3" -Recurse |
      Where-Object { $_.PSIsContainer -or $_.Extension -eq ".vst3" } | Select-Object -First 1
    if (-not $bundle) { throw "Expected ArSonKuPik.vst3 binary bundle missing from official release" }
    # End-to-end host proof: two actual plugin instances, mandatory macros,
    # startup plus bypass, finite DSP output. Fail package on any mismatch.
    $smoke=Get-ChildItem -Path "build/SC220BundledVstSmoke_artefacts" -Filter "*.exe" -File -Recurse |
      Where-Object { $_.FullName -match "\\Release\\" } | Select-Object -First 1
    if (-not $smoke) { throw "VST3 executable smoke test missing" }
    & $smoke.FullName $bundle.FullName
    if ($LASTEXITCODE -ne 0) { throw "Bundled ArSonKuPik VST3 binary failed host smoke test" }
    $exe=Get-ChildItem -Path "build/SC220Live_artefacts" -Recurse -Filter "*.exe" -File |
      Where-Object { $_.FullName -match "\\Release\\" } | Select-Object -First 1
    if (-not $exe) { throw "SC220 Windows Release EXE missing" }
    New-Item -ItemType Directory -Path "sc220-staged/Plugins" -Force | Out-Null
    Copy-Item -LiteralPath $exe.FullName -Destination "sc220-staged/"
    Copy-Item -LiteralPath $bundle.FullName -Destination "sc220-staged/Plugins/ArSonKuPik.vst3" -Recurse -Force
    "SC220 commit: 4b1466dd967e8c4d00ab839286a11aa473377640" | Set-Content "sc220-staged/BUILD-INFO.txt"
    "Pinned bundled VST3: v0.5.26 / SHA256 $actual" | Add-Content "sc220-staged/BUILD-INFO.txt"
    "PREVIEW: test ASIO 48 kHz / 256, 128, 64 samples; verify Voice & Music plugins and licensing before stable release." |
      Add-Content "sc220-staged/BUILD-INFO.txt"

    Write-Host 'Verify official ArSonVerb VST3 and bundle FX2' -ForegroundColor Cyan
    $ErrorActionPreference="Stop"
    $url="https://github.com/masarray/arsonverb/releases/download/v1.0.1/ArSonVerb-Windows-x64-VST3-v1.0.1.zip"
    $expected="41fdf9132f26e55a1671fe6f00409a5219199b245be4dbccb7615fc4dd7c3e7b"
    Invoke-WebRequest -Uri $url -OutFile "arsonverb-vst3.zip" -MaximumRedirection 5
    $actual=(Get-FileHash "arsonverb-vst3.zip" -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -cne $expected) { throw "ArSonVerb SHA256 mismatch: $actual" }
    Expand-Archive -Path "arsonverb-vst3.zip" -DestinationPath "verb-unpacked" -Force
    # Select the outermost VST3 package. Directory bundles can contain
    # another .vst3 binary inside, which must NOT be copied twice.
    $bundle=Get-ChildItem "verb-unpacked" -Directory -Recurse -Force |
      Where-Object { $_.Name.EndsWith('.vst3',[StringComparison]::OrdinalIgnoreCase) } |
      Sort-Object { $_.FullName.Length } | Select-Object -First 1
    if (-not $bundle) {
      $bundle=Get-ChildItem "verb-unpacked" -File -Recurse -Force |
        Where-Object { $_.Name.EndsWith('.vst3',[StringComparison]::OrdinalIgnoreCase) } |
        Select-Object -First 1
    }
    if (-not $bundle) { throw "Official ArSonVerb VST3 not found" }
    Copy-Item -LiteralPath $bundle.FullName -Destination "sc220-staged/Plugins/ArSonVerb.vst3" -Recurse -Force
    "Bundled ArSonVerb v1.0.1: SHA256 $actual" | Add-Content "sc220-staged/BUILD-INFO.txt"
    # Regenerate artifact so the signed-in CI user downloads ONE complete
    # SC220+ArSonKuPik+ArSonVerb ZIP, not a partial plugin set.

    Write-Host 'Retrieve SHA256-pinned ArSonEQ and ArSonComp from sibling releases' -ForegroundColor Cyan
    $ErrorActionPreference = 'Stop'
    python scripts/stage_sc220_sibling_vst3.py --out "sc220-staged/Plugins"
    if ($LASTEXITCODE -ne 0) { throw 'Sibling VST3 provenance/integrity gate failed' }
    $smoke = Get-ChildItem "build/SC220BundledVstSmoke_artefacts" -Recurse -File -Filter "*.exe" |
      Where-Object { $_.FullName -match '\\Release\\' } | Select-Object -First 1
    if (-not $smoke) { throw 'Missing compiled VST3 host smoke executable' }
    foreach ($name in @('ArSonEQ','ArSonComp','ArSonVerb')) {
      $path = (Resolve-Path "sc220-staged/Plugins/$name.vst3").Path
      & $smoke.FullName --generic $path
      if ($LASTEXITCODE -ne 0) { throw "Host failed to instantiate/process $name" }
    }
    # All siblings use AGPL-3.0; include full licence text for Verb
    # as well as the separate EQ/Comp source/rights provenance.
    Copy-Item "sc220-staged/Plugins/ArSonEQ-AGPL-3.0.txt" "sc220-staged/Plugins/ArSonVerb-AGPL-3.0.txt" -Force
    Copy-Item THIRD_PARTY_NOTICES.md "sc220-staged/THIRD_PARTY_NOTICES.md" -Force
    "P16 pinned sibling VST3 binaries SHA256 verified; EQ/Comp/Verb host smoke PASS" |
      Add-Content "sc220-staged/BUILD-INFO.txt"

    Write-Host 'Verify final preview package and immutable receipt' -ForegroundColor Cyan
    $ErrorActionPreference = 'Stop'
    Copy-Item "docs/P24_HARDWARE_ACCEPTANCE.md" "sc220-staged/HARDWARE-TEST.md" -Force
    Copy-Item "scripts/analyze_sc220_trace.py" "sc220-staged/analyze_sc220_trace.py" -Force
    Compress-Archive -Path "sc220-staged/*" -DestinationPath "SC220-Live-Windows-x64-VST3-bundled-preview.zip" -CompressionLevel Optimal -Force
    python scripts/verify_sc220_preview.py "SC220-Live-Windows-x64-VST3-bundled-preview.zip" --commit "4b1466dd967e8c4d00ab839286a11aa473377640" --receipt "SC220-preview-receipt.json"
    if ($LASTEXITCODE -ne 0) { throw 'P24 final ZIP integrity gate failed' }
    Write-Host 'Package and matching receipt ready for local physical acceptance.' -ForegroundColor Green
    Write-Host (Join-Path $target 'SC220-Live-Windows-x64-VST3-bundled-preview.zip')
    Write-Host (Join-Path $target 'SC220-preview-receipt.json')
    Write-Host 'Keep the matching receipt; do not reuse the historical CI package hash.'
    Write-Host 'Do not distribute. Run HARDWARE-TEST.md after extracting the full ZIP.'
} finally {
    Pop-Location
}

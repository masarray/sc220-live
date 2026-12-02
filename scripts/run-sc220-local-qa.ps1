param(
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [string]$BuildDir = 'build-sc220',
    [switch]$Clean,
    [switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
Push-Location $root
try {
    $build = Join-Path $root $BuildDir
    if ($Clean -and $SkipBuild) { throw 'Clean and SkipBuild are mutually exclusive.' }
    if ($Clean -and (Test-Path -LiteralPath $build)) {
        throw 'Choose a fresh build directory; existing directories are not deleted automatically.'
    }
    $commit = (& git rev-parse HEAD).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Cannot determine source SHA.' }

    # Same source gates and compiled targets as the current public Windows CI.
    foreach ($audit in @('qa/audit_sc220_public_tree.py','qa/audit_sc220_asio_vst3.py','qa/test_p24_qualification.py')) {
        & python $audit
        if ($LASTEXITCODE -ne 0) { throw "Source gate failed: $audit" }
    }
    & cmake -P qa/verify_effective_cmake_pipeline.cmake
    if ($LASTEXITCODE -ne 0) { throw 'Generated source contract failed.' }
    if (-not $SkipBuild) {
        & cmake -S . -B $build -G 'Visual Studio 17 2022' -A x64 "-DSC220_BUILD_COMMIT=$commit"
        if ($LASTEXITCODE -ne 0) { throw 'Configure failed.' }
        & cmake --build $build --config $Configuration --target SC220Live SC220LoudnessAudit SC220ProgrammeAnalyzerAudit SC220PleasantPresenceAudit SC220BundledVstSmoke SC220BroadcastIsolationAudit SC220RealtimeTelemetryAudit SC220HardwareTraceAudit --parallel 3
        if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
    } else {
        $cache = Join-Path $build 'CMakeCache.txt'
        if (-not (Test-Path -LiteralPath $cache -PathType Leaf)) { throw 'Existing CMake cache is required for SkipBuild.' }
        $expected = "SC220_BUILD_COMMIT:STRING=$commit"
        if (-not (Select-String -LiteralPath $cache -SimpleMatch $expected -Quiet)) { throw 'Existing build was configured for another commit.' }
        Write-Warning 'SkipBuild: testing existing binaries; this is not proof they were rebuilt from HEAD.'
    }
    & ctest --test-dir $build -C $Configuration --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw 'CTest failed.' }
    & git diff --check
    if ($LASTEXITCODE -ne 0) { throw 'git diff --check failed.' }
    Write-Host "Local host source gates and CTest PASS: $commit"
    Write-Host 'External VST3 binary smoke, distribution rights, and physical acceptance are separate gates.'
} finally {
    Pop-Location
}

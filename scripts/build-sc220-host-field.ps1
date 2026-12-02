param([string]$BuildDir = 'build-sc220-host-field')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
Push-Location $root
try {
    $commit = (& git rev-parse HEAD).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Cannot determine source SHA.' }
    if (& git status --porcelain --untracked-files=no) { throw 'Tracked source must be clean.' }
    $short = $commit.Substring(0,12)
    $zip = "dist/SC220-Live-host-QA-$short.zip"
    $receipt = "dist/SC220-Live-host-QA-$short.json"
    if ((Test-Path $zip) -or (Test-Path $receipt)) { throw 'Package already exists; preserve immutable artifacts.' }
    & (Join-Path $PSScriptRoot 'run-sc220-local-qa.ps1') -BuildDir $BuildDir
    & python scripts/package_sc220_host_qa.py --build $BuildDir --commit $commit --output $zip --receipt $receipt
    if ($LASTEXITCODE -ne 0) { throw 'Host-only package failed.' }
    Write-Host "LOCAL OWNER QA ONLY: $zip"
    Write-Host 'No external plugins, public release, or physical acceptance is implied.'
} finally { Pop-Location }

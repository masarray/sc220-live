# SC220-LIVE P25: local field package only. No publication or installer.
param(
    [Parameter(Mandatory=$true)][string]$Repository,
    [string]$Worktree = 'C:\sc220-p25-field'
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0
if ($env:OS -ne 'Windows_NT') { throw 'Run on the Windows x64 development workstation.' }
foreach ($command in @('git','cmake','ctest','python')) {
    if (-not (Get-Command $command -ErrorAction SilentlyContinue)) { throw "Missing prerequisite: $command" }
}
$repo = (Resolve-Path -LiteralPath $Repository).Path
$target = [IO.Path]::GetFullPath($Worktree)
if (Test-Path -LiteralPath $target) { throw 'Worktree already exists. Choose a new unused path.' }
$production = '4b1466dd967e8c4d00ab839286a11aa473377640'
$handoff = 'aae8df07131a4156b9038a111ab3e49fc2f6ad9a'
$origin = (& git -C $repo remote get-url origin)
if ($LASTEXITCODE -ne 0 -or $origin -notmatch '^(https://github\.com/|git@github\.com:|ssh://git@github\.com/)masarray/sc220-live(\.git)?/?$') {
    throw 'Repository origin must be masarray/sc220-live.'
}
& git -C $repo fetch --no-tags origin ui/sc220-p25-industrial-console qa/sc220-p25-local-field-handoff
if ($LASTEXITCODE -ne 0) { throw 'Fetch failed; no build started.' }
& git -C $repo cat-file -e "$production^{commit}"
if ($LASTEXITCODE -ne 0) { throw 'Qualified production commit missing.' }
& git -C $repo cat-file -e "$handoff^{commit}"
if ($LASTEXITCODE -ne 0) { throw 'Pinned handoff commit missing.' }
$source = & git -C $repo show "$($handoff):scripts/build-p25-local-field.ps1"
if ($LASTEXITCODE -ne 0 -or -not $source) { throw 'Could not read pinned launcher.' }
$launcher = Join-Path ([IO.Path]::GetTempPath()) ("sc220-p25-field-" + [Guid]::NewGuid().ToString('N') + '.ps1')
try {
    $source | Set-Content -LiteralPath $launcher -Encoding UTF8
    & $launcher -Repository $repo -Worktree $target
    $zip = Join-Path $target 'SC220-Live-Windows-x64-VST3-bundled-preview.zip'
    $receipt = Join-Path $target 'SC220-preview-receipt.json'
    if (-not (Test-Path -LiteralPath $zip -PathType Leaf) -or -not (Test-Path -LiteralPath $receipt -PathType Leaf)) {
        throw 'Build did not produce both ZIP and receipt.'
    }
    Write-Host ('Local ZIP SHA-256: ' + (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash)
    Write-Host 'Next: extract entire ZIP and run HARDWARE-TEST.md. No physical PASS is implied.'
} finally {
    if (Test-Path -LiteralPath $launcher) { Remove-Item -LiteralPath $launcher -Force }
}

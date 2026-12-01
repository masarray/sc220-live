# Launch only the exact, locally qualified P25 package. No installation or publication.
param(
    [string]$Worktree = 'C:\sc220-p25-field',
    [string]$Destination = 'C:\sc220-p25-4b1466d-run'
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0
if ($env:OS -ne 'Windows_NT') { throw 'Windows is required.' }
$expected = '4b1466dd967e8c4d00ab839286a11aa473377640'
$root = (Resolve-Path -LiteralPath $Worktree).Path
$zip = Join-Path $root 'SC220-Live-Windows-x64-VST3-bundled-preview.zip'
$receiptPath = Join-Path $root 'SC220-preview-receipt.json'
$receipt = Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json
if ($receipt.schema -ne 1 -or $receipt.commit -cne $expected) { throw 'Wrong source commit in local receipt.' }
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ine $receipt.sha256) { throw 'ZIP hash mismatch.' }
$members = @($receipt.members | Where-Object { $_.path -match '^[^/\\]+\.exe$' })
if ($members.Count -ne 1) { throw 'Expected one application executable in receipt.' }
$member = $members[0]
$processName = [IO.Path]::GetFileNameWithoutExtension($member.path)
function Assert-NoOldInstance {
    $running = @(Get-Process -ErrorAction Stop | Where-Object {
        $_.ProcessName -ieq $processName -or $_.ProcessName -match '^SC220[\s._-]*Live'
    })
    if ($running.Count -gt 0) {
        $running | Select-Object Id, ProcessName, Path | Format-Table -AutoSize | Out-Host
        throw 'SC220 Live is already running. Stop any live session, then tray icon > Exit SC220 Live. Do not just click X.'
    }
}
Assert-NoOldInstance
$dest = [IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $dest) { throw 'Choose a new, unused extraction directory.' }
# Revalidate the complete archive using the exact source's verifier.
if ((& git -C $root rev-parse HEAD).Trim() -cne $expected -or $LASTEXITCODE -ne 0) { throw 'Wrong worktree.' }
$checkReceipt = Join-Path ([IO.Path]::GetTempPath()) ('sc220-verify-' + [Guid]::NewGuid().ToString('N') + '.json')
try {
    & python (Join-Path $root 'scripts/verify_sc220_preview.py') $zip --commit $expected --receipt $checkReceipt
    if ($LASTEXITCODE -ne 0) { throw 'Package verification failed.' }
    $check = Get-Content -LiteralPath $checkReceipt -Raw | ConvertFrom-Json
    if ($check.sha256 -ine $receipt.sha256) { throw 'Recomputed receipt mismatch.' }
    $actualMember = @($check.members | Where-Object { $_.path -ceq $member.path })
    if ($actualMember.Count -ne 1 -or $actualMember[0].sha256 -ine $member.sha256) { throw 'EXE receipt mismatch.' }
    Expand-Archive -LiteralPath $zip -DestinationPath $dest
    $exe = Join-Path $dest $member.path
    foreach ($entry in $check.members) {
        $path = Join-Path $dest $entry.path
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $entry.sha256) { throw "Extracted file hash mismatch: $($entry.path)" }
    }
    Assert-NoOldInstance
    Write-Host "Source: $expected"
    Write-Host "Launching exact EXE: $exe"
    Write-Host "EXE SHA-256: $($member.sha256)"
    $process = Start-Process -FilePath $exe -WorkingDirectory $dest -PassThru
    Start-Sleep -Seconds 2
    $process.Refresh()
    if ($process.HasExited) { throw 'New process exited during startup; check for an existing instance or startup failure.' }
    $running = Get-Process -Id $process.Id -ErrorAction Stop
    if ($running.Path -ine $exe) { throw 'Running executable path mismatch.' }
    $running | Select-Object Id, ProcessName, Path | Format-List | Out-Host
    Write-Host 'Verified process path and package. Visual/audio acceptance still requires operator inspection.'
} finally {
    if (Test-Path -LiteralPath $checkReceipt) { Remove-Item -LiteralPath $checkReceipt -Force }
}

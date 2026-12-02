param(
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [switch]$Clean,
    [switch]$NoExplorer
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$build = Join-Path $root 'build-sc220'
if ($Clean -and (Test-Path -LiteralPath $build)) { throw 'Choose a new build directory or remove the existing build-sc220 directory yourself after closing SC220.' }
$commit = (& git -C $root rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Cannot determine source SHA.' }
& cmake -S $root -B $build -G 'Visual Studio 17 2022' -A x64 "-DSC220_BUILD_COMMIT=$commit"
if ($LASTEXITCODE -ne 0) { throw 'Configure failed.' }
& cmake --build $build --config $Configuration --target SC220Live --parallel 3
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
$exe = Join-Path $build "SC220Live_artefacts\$Configuration\SC220 Live.exe"
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Expected application missing.' }
Write-Host "Source: $commit"
Write-Host "Executable: $exe"
Write-Host 'External plugins are not included; install independently under their own terms.'
if (-not $NoExplorer) { Start-Process explorer.exe -ArgumentList "/select,`"$exe`"" }

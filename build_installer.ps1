# Build Vefurl and its NSIS installer (3 languages: English, Simplified/Traditional Chinese).
# Usage: .\build_installer.ps1 [-Version x.y.z] [-SkipAppBuild]
param(
    [string]$Version = '',
    [switch]$SkipAppBuild
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

if ([string]::IsNullOrWhiteSpace($Version)) {
    $versionLine = Select-String -Path (Join-Path $root 'native\vefurl_zip.c') `
        -Pattern '^#define\s+VF_VERSION\s+"([^"]+)"' | Select-Object -First 1
    if (-not $versionLine) { throw 'cannot find VF_VERSION in native\vefurl_zip.c' }
    $Version = $versionLine.Matches[0].Groups[1].Value
}
if ($Version -notmatch '^\d+\.\d+\.\d+$') {
    throw "invalid installer version '$Version' (expected x.y.z)"
}

if (-not $SkipAppBuild) {
    & (Join-Path $root 'build.ps1')
    if ($LASTEXITCODE -ne 0) { throw "app build failed: $LASTEXITCODE" }
}

$makensis = Join-Path $root 'third_party\nsis\makensis.exe'
if (-not (Test-Path $makensis)) {
    throw 'makensis.exe not found at third_party\nsis\makensis.exe'
}
$nsi = Join-Path $root 'installer\vefurl.nsi'
$out = Join-Path $root 'dist'
if (-not (Test-Path (Join-Path $out 'vefurl.exe'))) {
    throw 'missing dist\vefurl.exe; run build.ps1 first'
}
foreach ($needed in 'vefurl_cli.exe', 'vefurl_zip.pyd', 'python315.dll', '7za.exe', 'vefurl.ico', 'vefurl_logo_1024.png') {
    if (-not (Test-Path (Join-Path $out $needed))) {
        throw "missing dist\$needed; run build.ps1 first"
    }
}

& $makensis /V3 "/DAPP_VERSION=$Version" "/DROOT=$root" "/DOUTDIR=$out" $nsi
if ($LASTEXITCODE -ne 0) { throw "makensis failed: $LASTEXITCODE" }

$setup = Join-Path $out "Vefurl-Setup-$Version.exe"
if (-not (Test-Path $setup)) { throw "installer not produced: $setup" }
$hash = (Get-FileHash $setup -Algorithm SHA256).Hash
Write-Host "built $setup ($((Get-Item $setup).Length) bytes, SHA256 $hash)"

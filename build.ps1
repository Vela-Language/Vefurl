# Vefurl build script (PowerShell only; no Python project files).
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$dist = Join-Path $root 'dist'
$native = Join-Path $root 'native'
$miniz = Join-Path $root 'third_party\miniz\src'

New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item (Join-Path $native 'python315.dll') (Join-Path $dist 'python315.dll') -Force
Copy-Item (Join-Path $root 'assets\vefurl.ico') (Join-Path $dist 'vefurl.ico') -Force
Copy-Item (Join-Path $root 'assets\vefurl_logo_1024.png') (Join-Path $dist 'vefurl_logo_1024.png') -Force
Copy-Item (Join-Path $root 'third_party\7zip\7za.exe') (Join-Path $dist '7za.exe') -Force
New-Item -ItemType Directory -Force (Join-Path $dist 'icons') | Out-Null
Copy-Item (Join-Path $root 'assets\icons\*.svg') (Join-Path $dist 'icons') -Force

$pyinc = $null
foreach ($cand in 'H:\Python3.15.2\include', 'C:\Python313\include') {
    if (Test-Path (Join-Path $cand 'Python.h')) { $pyinc = $cand; break }
}
if (-not $pyinc) { throw 'Python.h not found (expected H:\Python3.15.2\include or C:\Python313\include)' }

$gcc = (Get-Command gcc -ErrorAction SilentlyContinue).Source
if (-not $gcc) { throw 'gcc not found on PATH' }

& $gcc -shared -O2 -static-libgcc -D_CRT_SECURE_NO_WARNINGS `
    -I $pyinc -I $miniz -I (Join-Path $root 'third_party\nanosvg') `
    (Join-Path $native 'vefurl_zip.c') `
    (Join-Path $native 'vefurl_svg.c') `
    (Join-Path $miniz 'miniz.c') `
    (Join-Path $miniz 'miniz_tdef.c') `
    (Join-Path $miniz 'miniz_tinfl.c') `
    (Join-Path $miniz 'miniz_zip.c') `
    -o (Join-Path $dist 'vefurl_zip.pyd') `
    (Join-Path $native 'python315.dll') `
    -lshell32 -ladvapi32 -lgdiplus -lgdi32 -luser32 -lcomctl32 -lcomdlg32 -lmsimg32 -lole32 -luuid
if ($LASTEXITCODE -ne 0) { throw "gcc failed: $LASTEXITCODE" }

Push-Location $root
try {
    & vela build vefurl.vl -o (Join-Path $dist 'vefurl_cli.exe') --boxed
    if ($LASTEXITCODE -ne 0) { throw "vela build (cli) failed: $LASTEXITCODE" }
    & vela build vefurl.vl -o (Join-Path $dist 'vefurl.exe') --boxed
    if ($LASTEXITCODE -ne 0) { throw "vela build (gui) failed: $LASTEXITCODE" }
} finally {
    Pop-Location
}

# Embed the Vefurl icon into both PE builds.
$ico = Join-Path $root 'assets\vefurl.ico'
& (Join-Path $root 'tools\embed_icon.ps1') -Exe (Join-Path $dist 'vefurl.exe') -Ico $ico
& (Join-Path $root 'tools\embed_icon.ps1') -Exe (Join-Path $dist 'vefurl_cli.exe') -Ico $ico

# Vela emits the console subsystem (3); switch vefurl.exe to WINDOWS_GUI (2)
# so double-clicking the desktop app never flashes a console window.
$exe = Join-Path $dist 'vefurl.exe'
$bytes = [System.IO.File]::ReadAllBytes($exe)
$pe = [System.BitConverter]::ToInt32($bytes, 0x3C)
$magic = [System.BitConverter]::ToUInt16($bytes, $pe + 24)
$subOff = $pe + 24 + 68
$oldSub = [System.BitConverter]::ToUInt16($bytes, $subOff)
if ($magic -ne 0x20b -or $oldSub -ne 3) {
    throw "unexpected PE layout: magic=0x$($magic.ToString('x')) subsystem=$oldSub"
}
$bytes[$subOff] = 2
$bytes[$subOff + 1] = 0
[System.IO.File]::WriteAllBytes($exe, $bytes)

Write-Host "built $dist\vefurl.exe (GUI)"
Write-Host "built $dist\vefurl_cli.exe (CLI)"
Write-Host "built $dist\vefurl_zip.pyd"

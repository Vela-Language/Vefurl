# Vefurl vs bundled 7za benchmark (PowerShell only; no Python project files).
# Usage: .\tools\benchmark.ps1 -WorkRoot I:\Project\Vela-Lang\temp\vefurl_benchmark -Iterations 3
param(
    [string]$Vefurl = (Join-Path $PSScriptRoot '..\dist\vefurl_cli.exe'),
    [string]$SevenZip = (Join-Path $PSScriptRoot '..\dist\7za.exe'),
    [string]$WorkRoot = (Join-Path ([IO.Path]::GetTempPath()) 'vefurl-benchmark'),
    [int]$Iterations = 3,
    [string]$JsonOut = ''
)
$ErrorActionPreference = 'Stop'

$Vefurl = (Resolve-Path -LiteralPath $Vefurl).Path
$SevenZip = (Resolve-Path -LiteralPath $SevenZip).Path
if ($Iterations -lt 1) { throw 'Iterations must be >= 1' }
New-Item -ItemType Directory -Force -Path $WorkRoot | Out-Null
$benchRoot = Join-Path $WorkRoot 'bench-v1'
$corpus = Join-Path $benchRoot 'corpus'

function New-BenchmarkCorpus {
    param([string]$Root)
    if (Test-Path -LiteralPath (Join-Path $Root '.ready')) { return }
    if (Test-Path -LiteralPath $Root) { Remove-Item -LiteralPath $Root -Recurse -Force }
    $dirs = 'text', 'random', 'mixed', 'large'
    foreach ($d in $dirs) { New-Item -ItemType Directory -Force -Path (Join-Path $Root $d) | Out-Null }
    $rng = [System.Random]::new(20270101)
    $line = "Vefurl benchmark corpus; deterministic repeated content for compression measurement. 0123456789`n"
    $block = $line * 70
    $utf8 = [System.Text.Encoding]::UTF8

    # Highly compressible Unicode-named text files (~5 MB).
    for ($i = 1; $i -le 80; $i++) {
        $name = if ($i -le 8) { ('中文 文档-{0:D2}.txt' -f $i) } else { ('doc-{0:D3}.txt' -f $i) }
        $path = Join-Path (Join-Path $Root 'text') $name
        $extra = $block.Substring(0, [Math]::Min(8192, $block.Length))
        $text = if ($i % 5 -eq 0) { $block + $extra } else { $block * 2 }
        $bytes = $utf8.GetBytes($text)
        if ($bytes.Length -gt 65536) { $bytes = $bytes[0..65535] }
        [IO.File]::WriteAllBytes($path, $bytes)
    }
    # Incompressible random data (~6 MB).
    for ($i = 1; $i -le 24; $i++) {
        $bytes = [byte[]]::new(262144)
        $rng.NextBytes($bytes)
        $path = Join-Path (Join-Path $Root 'random') ('random-{0:D2}.bin' -f $i)
        [IO.File]::WriteAllBytes($path, $bytes)
    }
    # Mixed compressible/incompressible (~5 MB).
    for ($i = 1; $i -le 40; $i++) {
        $size = 131072
        $bytes = [byte[]]::new($size)
        $r = [byte[]]::new(65536); $rng.NextBytes($r)
        [Array]::Copy($r, 0, $bytes, 0, 65536)
        $t = $utf8.GetBytes(($block * 4))
        $take = [Math]::Min(65536, $t.Length)
        [Array]::Copy($t, 0, $bytes, 65536, $take)
        $path = Join-Path (Join-Path $Root 'mixed') ('mixed-{0:D2}.dat' -f $i)
        [IO.File]::WriteAllBytes($path, $bytes)
    }
    # Large repetitive text files (~4 MB).
    for ($i = 1; $i -le 4; $i++) {
        $path = Join-Path (Join-Path $Root 'large') ('large-text-{0}.txt' -f $i)
        $text = $block * 140
        $bytes = $utf8.GetBytes($text)
        if ($bytes.Length -gt 1048576) { $bytes = $bytes[0..1048575] }
        [IO.File]::WriteAllBytes($path, $bytes)
    }
    Set-Content -LiteralPath (Join-Path $Root '.ready') -Value 'ready' -Encoding ASCII
}

New-BenchmarkCorpus -Root $corpus
# Clean generated archives and extracts from previous runs.
foreach ($sub in 'out', 'extract') {
    $p = Join-Path $benchRoot $sub
    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $p | Out-Null
}
$outDir = Join-Path $benchRoot 'out'
$extractDir = Join-Path $benchRoot 'extract'
$rawFiles = @(Get-ChildItem -LiteralPath $corpus -Recurse -File)
$rawBytes = ($rawFiles | Measure-Object -Property Length -Sum).Sum

function Invoke-Timed {
    param([scriptblock]$Action, [int]$Runs)
    $null = & $Action 'warmup'
    $times = [System.Collections.Generic.List[double]]::new()
    for ($i = 0; $i -lt $Runs; $i++) {
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        & $Action "run$i"
        $sw.Stop()
        $times.Add($sw.Elapsed.TotalSeconds)
    }
    $sorted = @($times | Sort-Object)
    $median = $sorted[[int][Math]::Floor($sorted.Count / 2)]
    [pscustomobject]@{
        seconds = @($times | ForEach-Object { [Math]::Round($_, 3) })
        median_seconds = [Math]::Round($median, 3)
        min_seconds = [Math]::Round($sorted[0], 3)
        max_seconds = [Math]::Round($sorted[-1], 3)
    }
}

function Get-TreeDigest {
    param([string]$Root)
    $lines = [System.Collections.Generic.List[string]]::new()
    foreach ($f in (Get-ChildItem -LiteralPath $Root -Recurse -File | Sort-Object FullName)) {
        $rel = $f.FullName.Substring($Root.Length).TrimStart('\').Replace('\', '/')
        $lines.Add($rel + '|' + (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash)
    }
    $joined = ($lines -join "`n")
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($joined)
    return -join ($sha.ComputeHash($bytes) | ForEach-Object { $_.ToString('x2') })
}

Push-Location -LiteralPath $benchRoot
try {
    $vefurlCreate = {
        param($tag)
        $arc = "out\zip_vefurl_$tag.zip"
        $o = & $Vefurl create $arc 'corpus' -9 -q 2>&1
        if ($LASTEXITCODE -ne 0) { throw "Vefurl create failed: $($o -join ' ')" }
    }
    $sevenZipZipCreate = {
        param($tag)
        $arc = "out\zip_7za_$tag.zip"
        $o = & $SevenZip a -tzip -mx=9 -y -bso0 -bsp0 $arc 'corpus' 2>&1
        if ($LASTEXITCODE -ne 0) { throw "7za zip create failed: $($o -join ' ')" }
    }
    $sevenZip7zCreate = {
        param($tag)
        $arc = "out\sevenz_7za_$tag.7z"
        $o = & $SevenZip a -t7z -mx=9 -y -bso0 -bsp0 $arc 'corpus' 2>&1
        if ($LASTEXITCODE -ne 0) { throw "7za 7z create failed: $($o -join ' ')" }
    }

    Write-Host "Benchmark corpus: $($rawFiles.Count) files, $rawBytes bytes"
    Write-Host 'Warming up and measuring ZIP creation...'
    $results = [ordered]@{}
    $results['create_zip_vefurl'] = Invoke-Timed -Action $vefurlCreate -Runs $Iterations
    $results['create_zip_7za'] = Invoke-Timed -Action $sevenZipZipCreate -Runs $Iterations
    $results['create_7z_7za'] = Invoke-Timed -Action $sevenZip7zCreate -Runs $Iterations

    # Create a stable Vefurl ZIP for extraction benchmarks.
    $o = & $Vefurl create 'out\extract_source_vefurl.zip' 'corpus' -9 -q 2>&1
    if ($LASTEXITCODE -ne 0) { throw "source ZIP creation failed: $($o -join ' ')" }

    $vefurlExtract = {
        param($tag)
        $dest = "extract\vefurl_$tag"
        $o = & $Vefurl extract 'out\extract_source_vefurl.zip' $dest -f -q 2>&1
        if ($LASTEXITCODE -ne 0) { throw "Vefurl extract failed: $($o -join ' ')" }
    }
    $sevenZipExtract = {
        param($tag)
        $dest = "extract\sevenzip_$tag"
        $o = & $SevenZip x 'out\extract_source_vefurl.zip' "-o$dest" -y -bso0 -bsp0 2>&1
        if ($LASTEXITCODE -ne 0) { throw "7za extract failed: $($o -join ' ')" }
    }
    Write-Host 'Measuring ZIP extraction...'
    $results['extract_zip_vefurl'] = Invoke-Timed -Action $vefurlExtract -Runs $Iterations
    $results['extract_zip_7za'] = Invoke-Timed -Action $sevenZipExtract -Runs $Iterations

    $vefurlTest = {
        param($tag)
        $o = & $Vefurl test 'out\extract_source_vefurl.zip' 2>&1
        if ($LASTEXITCODE -ne 0) { throw "Vefurl test failed: $($o -join ' ')" }
    }
    $sevenZipTest = {
        param($tag)
        $o = & $SevenZip t 'out\extract_source_vefurl.zip' -bso0 -bsp0 2>&1
        if ($LASTEXITCODE -ne 0) { throw "7za test failed: $($o -join ' ')" }
    }
    Write-Host 'Measuring ZIP test...'
    $results['test_zip_vefurl'] = Invoke-Timed -Action $vefurlTest -Runs $Iterations
    $results['test_zip_7za'] = Invoke-Timed -Action $sevenZipTest -Runs $Iterations

    $last = "run$($Iterations - 1)"
    $zipV = "out\zip_vefurl_$last.zip"
    $zipS = "out\zip_7za_$last.zip"
    $seven = "out\sevenz_7za_$last.7z"
    $sizes = [ordered]@{
        raw_bytes = [int64]$rawBytes
        vefurl_zip_bytes = (Get-Item -LiteralPath $zipV).Length
        sevenzip_zip_bytes = (Get-Item -LiteralPath $zipS).Length
        sevenzip_7z_bytes = (Get-Item -LiteralPath $seven).Length
    }
    $digest = Get-TreeDigest -Root $corpus
    $vDigest = Get-TreeDigest -Root (Join-Path $extractDir "vefurl_$last\corpus")
    $sDigest = Get-TreeDigest -Root (Join-Path $extractDir "sevenzip_$last\corpus")
    $vVersion = (& $Vefurl version) -join ' '
    $sevenVersion = (& $SevenZip 2>&1 | Select-Object -First 3 | Where-Object { $_ -match '7-Zip' } | Select-Object -First 1)
    $os = Get-CimInstance Win32_OperatingSystem
    $cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
    $meta = [ordered]@{
        vefurl_version = $vVersion.Trim()
        sevenzip_version = "$sevenVersion".Trim()
        ps_version = "$($PSVersionTable.PSVersion)"
        os = "$($os.Caption) $($os.Version)"
        cpu = "$($cpu.Name)".Trim()
        logical_processors = $cpu.NumberOfLogicalProcessors
        corpus_files = $rawFiles.Count
        corpus_bytes = [int64]$rawBytes
        iterations = $Iterations
        generated_at = (Get-Date).ToString('yyyy-MM-dd HH:mm:ss')
    }
    $verification = [ordered]@{
        corpus_sha256 = $digest
        vefurl_extract_sha256 = $vDigest
        sevenzip_extract_sha256 = $sDigest
        vefurl_matches = ($digest -eq $vDigest)
        sevenzip_matches = ($digest -eq $sDigest)
    }
    $all = [ordered]@{ meta = $meta; sizes = $sizes; timings = $results; verification = $verification }
    Write-Host ''
    Write-Host "Vefurl: $($meta.vefurl_version) | 7za: $($meta.sevenzip_version)"
    Write-Host "Corpus: $($meta.corpus_files) files / $($meta.corpus_bytes) bytes | OS: $($meta.os) | CPU: $($meta.cpu)"
    foreach ($k in $results.Keys) {
        $r = $results[$k]
        Write-Host ("{0,-24} median {1,6:N3}s  min {2,6:N3}s  max {3,6:N3}s" -f $k, $r.median_seconds, $r.min_seconds, $r.max_seconds)
    }
    Write-Host ("Sizes: Vefurl ZIP {0} | 7za ZIP {1} | 7za 7z {2} | raw {3}" -f $sizes.vefurl_zip_bytes, $sizes.sevenzip_zip_bytes, $sizes.sevenzip_7z_bytes, $sizes.raw_bytes)
    Write-Host "Extract verification: Vefurl=$($verification.vefurl_matches), 7za=$($verification.sevenzip_matches)"
    if ($JsonOut) {
        $json = $all | ConvertTo-Json -Depth 8
        Set-Content -LiteralPath $JsonOut -Value $json -Encoding UTF8
        Write-Host "JSON: $JsonOut"
    }
} finally {
    Pop-Location
}

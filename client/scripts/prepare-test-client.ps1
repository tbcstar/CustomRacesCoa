param(
    [string]$LiveClient = 'D:\Game\CoA-live-64',
    [string]$TestDir    = 'D:\DSH-source\CoA-Client\test-client',
    [string]$BuiltExe   = ''
)

$ErrorActionPreference = 'Stop'

New-Item -ItemType Directory -Force -Path $TestDir | Out-Null

foreach ($name in (Get-ChildItem $LiveClient -File | Select-Object -ExpandProperty Name)) {
    Copy-Item (Join-Path $LiveClient $name) (Join-Path $TestDir $name) -Force
}

if ($BuiltExe -and (Test-Path $BuiltExe)) {
    Copy-Item $BuiltExe (Join-Path $TestDir 'CoA64.exe') -Force
    Write-Host "built client -> $TestDir\CoA64.exe"
}

$dataDir = Join-Path $TestDir 'Data'
if (Test-Path $dataDir) { Remove-Item $dataDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $dataDir | Out-Null
foreach ($entry in Get-ChildItem (Join-Path $LiveClient 'Data')) {
    $dst = Join-Path $dataDir $entry.Name
    if ($entry.PSIsContainer) {
        cmd /c mklink /J "$dst" "$($entry.FullName)" | Out-Null
    }
    else {
        cmd /c mklink /H "$dst" "$($entry.FullName)" | Out-Null
    }
}

foreach ($dir in 'Interface', 'x64') {
    $target = Join-Path $TestDir $dir
    if (Test-Path $target) { Remove-Item $target -Recurse -Force }
    cmd /c mklink /J "$target" (Join-Path $LiveClient $dir) | Out-Null
}

foreach ($dir in 'WTF', 'Cache', 'Logs', 'Errors', 'DLL_Logs') {
    New-Item -ItemType Directory -Force -Path (Join-Path $TestDir $dir) | Out-Null
}

Write-Host "test client ready: $TestDir (Data files hard-linked, sub-dirs and Interface/x64 junctions; the live client is not modified)"

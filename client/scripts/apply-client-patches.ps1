param(
    [Parameter(Mandatory = $true)][string]$ClientDir,
    [string]$PackageClient = 'D:\DSH-source\CoA Custom Races\CoA-Custom\files\client',
    [ValidateSet('minimal', 'race', 'full')][string]$Set = 'minimal',
    [switch]$Apply
)

$ErrorActionPreference = 'Stop'

$sets = @{
    minimal = @('patch-T.MPQ')
    race    = @('patch-T.MPQ', 'patch-ZEA.MPQ', 'patch-ZES.MPQ', 'patch-ZE1.MPQ', 'patch-ZE2.MPQ', 'patch-ZE3.MPQ')
    full    = @()
}

if ($Set -eq 'full') {
    $files = Get-ChildItem $PackageClient -File | Select-Object -ExpandProperty Name
}
else {
    $files = $sets[$Set]
}

$missing = @($files | Where-Object { -not (Test-Path (Join-Path $PackageClient $_)) })
if ($missing.Count -gt 0) { throw "missing in package: $($missing -join ', ')" }

$dataDir = Join-Path $ClientDir 'Data'
New-Item -ItemType Directory -Force -Path $dataDir | Out-Null

$backup = Join-Path $ClientDir ('_coa_backup_' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
if ($Apply) { New-Item -ItemType Directory -Force -Path (Join-Path $backup 'Data') | Out-Null }

foreach ($name in $files) {
    $target = if ($name -like '*.mpq' -or $name -like '*.MPQ') { Join-Path $dataDir $name } else { Join-Path $ClientDir $name }
    if ($Apply) {
        if (Test-Path $target) { Copy-Item $target (Join-Path (Join-Path $backup 'Data') $name) -Force }
        Copy-Item (Join-Path $PackageClient $name) $target -Force
        Write-Host "applied $name"
    }
    else {
        Write-Host "would apply $name -> $target"
    }
}

if (-not $Apply) { Write-Host 'dry run; pass -Apply to copy (existing files are backed up)' }

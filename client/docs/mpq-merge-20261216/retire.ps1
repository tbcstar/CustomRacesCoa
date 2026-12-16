#requires -Version 5.1
<#
.SYNOPSIS
  DRY-RUN ONLY: list old owned fragment packages that may be retired after the
  merged package is installed. This script NEVER deletes, moves or modifies files.
.DESCRIPTION
  Reads the backup manifest in .tmp-mpqmerge-final\backup (32 old owned packages),
  checks that the merged package is installed with the expected SHA256, then for
  every old package checks:
    - it still exists in Data with the recorded size/SHA256;
    - an identical backup copy exists in backup\ with the recorded SHA256.
  Prints the candidate list and total reclaimable bytes. Any deletion must be
  approved separately by the user; this script intentionally provides no delete
  switch and performs no write operation.
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File .\retire.ps1
#>
[CmdletBinding()]
param(
  [string]$DataDir = 'D:\Game\ascension-live - 副本\Data',
  [string]$BackupDir = 'D:\DSH-source\.tmp-mpqmerge-final\backup',
  [string]$MergedName = 'patch-ZZZZZZZZZZZZZZZZZZZZZZZZZZZ.mpq',
  [string]$MergedSha = '89dafb70281c202ccad5252937225ab53a29624c96386380e81cb77142a1d65d'
)
$ErrorActionPreference = 'Stop'
$MergedBytes = 752780387

function Get-Sha256 {
  param([Parameter(Mandatory = $true)][string]$Path)
  return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

Write-Host '=== Retire candidates for old owned patches (DRY RUN, read-only, nothing will be deleted) ==='
$manifestPath = Join-Path $BackupDir 'backup-manifest.json'
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw "Backup manifest not found: $manifestPath" }
if (-not (Test-Path -LiteralPath $DataDir -PathType Container)) { throw "Data directory not found: $DataDir" }
$manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
$files = @($manifest.files)
if ($files.Count -ne 32) { throw "Unexpected backup manifest size: $($files.Count) (expected 32)" }

$mergedPath = Join-Path $DataDir $MergedName
$mergedOk = $false
if (Test-Path -LiteralPath $mergedPath -PathType Leaf) {
  $mItem = Get-Item -LiteralPath $mergedPath
  $mSha = Get-Sha256 -Path $mergedPath
  $mergedOk = ($mItem.Length -eq $MergedBytes -and $mSha -eq $MergedSha)
  Write-Host ("Merged package: exists={0} bytes={1} sha256={2} verified={3}" -f $true, $mItem.Length, $mSha, $mergedOk)
} else {
  Write-Host "Merged package: MISSING ($mergedPath)"
}
if (-not $mergedOk) {
  Write-Host 'ABORT: the merged package is not installed/verified. No old package can be recommended for retirement.'
  exit 1
}

$eligible = 0
$blocked = 0
$total = [int64]0
$index = 0
foreach ($f in $files) {
  $index++
  $name = [string]$f.name
  $expectedBytes = [int64]$f.bytes
  $expectedSha = ([string]$f.sha256).ToLowerInvariant()
  $dataPath = Join-Path $DataDir $name
  $bakPath = Join-Path $BackupDir $name
  $problems = @()
  if (-not (Test-Path -LiteralPath $dataPath -PathType Leaf)) {
    $problems += 'not in Data'
  } else {
    $dItem = Get-Item -LiteralPath $dataPath
    if ($dItem.Length -ne $expectedBytes) { $problems += "Data size $($dItem.Length) != $expectedBytes" }
    elseif ((Get-Sha256 -Path $dataPath) -ne $expectedSha) { $problems += 'Data sha256 differs from manifest' }
  }
  if (-not (Test-Path -LiteralPath $bakPath -PathType Leaf)) {
    $problems += 'backup missing'
  } else {
    $bItem = Get-Item -LiteralPath $bakPath
    if ($bItem.Length -ne $expectedBytes) { $problems += "backup size $($bItem.Length) != $expectedBytes" }
    elseif ((Get-Sha256 -Path $bakPath) -ne $expectedSha) { $problems += 'backup sha256 differs from manifest' }
  }
  if ($problems.Count -eq 0) {
    $eligible++
    $total += $expectedBytes
    Write-Host ("[{0,2}/32] ELIGIBLE  {1,-34} {2,12} B  sha256={3}" -f $index, $name, $expectedBytes, $expectedSha.Substring(0, 16))
  } else {
    $blocked++
    Write-Host ("[{0,2}/32] BLOCKED   {1,-34} {2,12} B  -- {3}" -f $index, $name, $expectedBytes, ($problems -join '; '))
  }
}
Write-Host ''
Write-Host ("Candidates verified eligible: {0}/32; blocked: {1}" -f $eligible, $blocked)
Write-Host ("Reclaimable if later approved: {0} bytes ({1:N1} MiB)" -f $total, ($total / 1MB))
if ($blocked -gt 0) {
  Write-Host 'Some candidates are blocked (see above); do not retire until resolved.'
  exit 2
}
Write-Host 'All 32 old owned packages are still present in Data and have verified identical backups.'
Write-Host 'DRY RUN COMPLETE: no file was deleted, moved or modified. Deletion requires the user''s explicit approval first.'
exit 0

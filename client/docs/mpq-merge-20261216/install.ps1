#requires -Version 5.1
<#
.SYNOPSIS
  Install (or verify) the merged client patch for 时光魔兽 (time-wow) into Data\.
.DESCRIPTION
  Copies ONLY the single merged "汉化 + 新种族" package into the client Data dir,
  verifies size + SHA256 before and after the copy, and confirms it is the last
  patch-*.mpq in ascending filename load order. Old fragment packages are left
  untouched; retiring them is a separate, deliberate step (see retire.ps1).
  Running the script again is idempotent when the target is already identical.
.PARAMETER Source
  Path of the built merged package (default: deliverables copy in .tmp-mpqmerge-final).
.PARAMETER DataDir
  Client Data directory (default: D:\Game\ascension-live - 副本\Data).
.PARAMETER Force
  Allow replacing a different existing target, or installing while a game
  client process appears to be running. Use only after closing the client.
.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1
#>
[CmdletBinding()]
param(
  [string]$Source = 'D:\DSH-source\.tmp-mpqmerge-final\deliverables\patch-ZZZZZZZZZZZZZZZZZZZZZZZZZZZ.mpq',
  [string]$DataDir = 'D:\Game\ascension-live - 副本\Data',
  [switch]$Force
)
$ErrorActionPreference = 'Stop'
$Name = 'patch-ZZZZZZZZZZZZZZZZZZZZZZZZZZZ.mpq'
$ExpectedSha = '89dafb70281c202ccad5252937225ab53a29624c96386380e81cb77142a1d65d'
$ExpectedBytes = 752780387

function Get-Sha256 {
  param([Parameter(Mandatory = $true)][string]$Path)
  return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Assert-LastPatch {
  param([Parameter(Mandatory = $true)][string]$Dir, [Parameter(Mandatory = $true)][string]$ExpectedLast)
  $patches = @(Get-ChildItem -LiteralPath $Dir -File | Where-Object { $_.Name -match '^patch-.*\.mpq$' } | Sort-Object -Property @{ Expression = { $_.Name.ToLowerInvariant() } })
  if ($patches.Count -eq 0) { throw "No patch-*.mpq found in $Dir" }
  $last = $patches[$patches.Count - 1]
  if ($last.Name -ne $ExpectedLast) {
    throw "Load-order check FAILED: last patch is [$($last.Name)], expected [$ExpectedLast]. Another patch would override the merged package."
  }
  Write-Host ("Load order OK: {0} patch-*.mpq present; last (winner) = {1}" -f $patches.Count, $last.Name)
  return $patches.Count
}

Write-Host '=== Merged patch installer (single merged package) ==='
if (-not (Test-Path -LiteralPath $DataDir -PathType Container)) { throw "Data directory not found: $DataDir" }
if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) { throw "Merged package source not found: $Source" }
$srcItem = Get-Item -LiteralPath $Source
if ($srcItem.Length -ne $ExpectedBytes) { throw "Source size mismatch: got $($srcItem.Length), expected $ExpectedBytes ($Source)" }
$srcSha = Get-Sha256 -Path $Source
if ($srcSha -ne $ExpectedSha) { throw "Source SHA256 mismatch: got $srcSha, expected $ExpectedSha ($Source)" }
Write-Host "Source verified: $Source"
Write-Host "  bytes=$($srcItem.Length) sha256=$srcSha"

$running = @()
foreach ($n in @('CoA64', 'Wow', 'Wow-64')) {
  if (@(Get-Process -Name $n -ErrorAction SilentlyContinue).Count -gt 0) { $running += $n }
}
if ($running.Count -gt 0 -and -not $Force) {
  throw "Game client process seems to be running ($($running -join ', ')). Close the client first, then rerun. (-Force overrides this safety check.)"
}

$target = Join-Path $DataDir $Name
$needCopy = $true
if (Test-Path -LiteralPath $target -PathType Leaf) {
  $tItem = Get-Item -LiteralPath $target
  $tSha = Get-Sha256 -Path $target
  if ($tItem.Length -eq $ExpectedBytes -and $tSha -eq $ExpectedSha) {
    Write-Host "Target already installed and identical: $target"
    $needCopy = $false
  } elseif (-not $Force) {
    throw "Target already exists with DIFFERENT content: $target (bytes=$($tItem.Length) sha256=$tSha). If you really want to replace it, rerun with -Force."
  } else {
    Write-Warning "Existing target differs and -Force was supplied; it will be replaced: $target"
  }
}

if ($needCopy) {
  $tmp = Join-Path $DataDir ($Name + '.installing')
  if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
  Write-Host "Copying merged package into Data (old fragment packages are NOT touched)..."
  Copy-Item -LiteralPath $Source -Destination $tmp -Force
  $tmpItem = Get-Item -LiteralPath $tmp
  $tmpSha = Get-Sha256 -Path $tmp
  if ($tmpItem.Length -ne $ExpectedBytes -or $tmpSha -ne $ExpectedSha) {
    Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
    throw "Copied temp file failed verification: bytes=$($tmpItem.Length) sha256=$tmpSha"
  }
  if (Test-Path -LiteralPath $target -PathType Leaf) {
    if (-not $Force) { Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue; throw "Target appeared during copy and -Force was not supplied: $target" }
    Remove-Item -LiteralPath $target -Force
  }
  Move-Item -LiteralPath $tmp -Destination $target
  $tItem = Get-Item -LiteralPath $target
  $tSha = Get-Sha256 -Path $target
  if ($tItem.Length -ne $ExpectedBytes -or $tSha -ne $ExpectedSha) {
    throw "FINAL verification FAILED for $target (bytes=$($tItem.Length) sha256=$tSha). Do not launch the client; restore from .tmp-mpqmerge-final\backup if needed."
  }
}

$targetItem = Get-Item -LiteralPath $target
$targetSha = Get-Sha256 -Path $target
if ($targetItem.Length -ne $ExpectedBytes -or $targetSha -ne $ExpectedSha) { throw 'Final target verification failed.' }
[void](Assert-LastPatch -Dir $DataDir -ExpectedLast $Name)
Write-Host ''
Write-Host 'INSTALL OK (verified)'
Write-Host "  target : $target"
Write-Host "  bytes  : $($targetItem.Length)"
Write-Host "  sha256 : $targetSha"
Write-Host '  old fragments in Data were NOT modified/deleted; retirement awaits explicit approval.'

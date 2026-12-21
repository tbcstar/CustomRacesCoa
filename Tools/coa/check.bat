@echo off
rem Build out\build\x64-Release and run both test suites (CoATests and Tools/coa unittest).
rem Output: the build log goes to out\check-build.log; the exit code is non-zero on any failure.
setlocal enabledelayedexpansion
cd /d "%~dp0..\.."

rem vcvars64.bat comes from whatever Visual Studio the machine has: ask vswhere for it. A
rem hard-coded Program Files path (2022\Enterprise) fails on every other edition or version.
rem Set VCVARS first to pin a toolset. Delayed expansion keeps "Program Files (x86)" intact.
if not defined VCVARS (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "!VSWHERE!" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" for /f "usebackq delims=" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find VC\Auxiliary\Build\vcvars64.bat`) do if not defined VCVARS set "VCVARS=%%i"
)
if not defined VCVARS (
    echo Cannot find vcvars64.bat. Install the MSVC C++ build tools, or set VCVARS to its path.
    exit /b 1
)
call "!VCVARS!" >nul || exit /b 1

rem cl prints its localized /showIncludes prefix as UTF-8, but CMake decodes it with the console code
rem page active at CONFIGURE time: a CP936 tree stores a prefix ninja never matches, every object gets #deps 0 and header edits stop rebuilding consumers. Probe cl, re-detect under UTF-8 when they disagree.
chcp 65001 >nul
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $b=Join-Path (Get-Location) 'out\build\x64-Release'; $rules=Join-Path $b 'CMakeFiles\rules.ninja'; if (Test-Path $rules) { $line=(Get-Content -LiteralPath $rules -Encoding UTF8 | Where-Object { $_ -like 'msvc_deps_prefix*' } | Select-Object -First 1); if ($line) { $stored=$line.Substring($line.IndexOf('=')+1).Trim(); $p=Join-Path $env:TEMP 'coa_showincludes_probe'; New-Item -ItemType Directory -Force -Path $p | Out-Null; Set-Content -LiteralPath (Join-Path $p 'p.h') -Value '#pragma once' -Encoding Ascii; Set-Content -LiteralPath (Join-Path $p 'p.cpp') -Value ('#include ' + [char]34 + 'p.h' + [char]34) -Encoding Ascii; Push-Location $p; cmd /c 'cl /nologo /showIncludes /c p.cpp > out.txt 2>&1'; $txt=[Text.Encoding]::UTF8.GetString([IO.File]::ReadAllBytes((Join-Path $p 'out.txt'))); Pop-Location; $live=$null; foreach ($l0 in $txt.Split([char]10)) { $l=$l0.TrimEnd(); if ($l -match '^(.*?:\s+)([A-Za-z]:\\.*\.[hH])$') { $live=$Matches[1].Trim(); break } }; if ($live -and $live -ne $stored) { Write-Host ('header-dep tracking BROKEN: stored [' + $stored + '] vs cl [' + $live + ']'); Get-ChildItem -Directory -LiteralPath (Join-Path $b 'CMakeFiles') | Where-Object { $_.Name -like '*-msvc*' } | Remove-Item -Recurse -Force; & cmake -B $b | Out-Null; $l2=(Get-Content -LiteralPath $rules -Encoding UTF8 | Where-Object { $_ -like 'msvc_deps_prefix*' } | Select-Object -First 1); $s2=if ($l2) { $l2.Substring($l2.IndexOf('=')+1).Trim() } else { '' }; if ($s2 -eq $live) { Write-Host 'header-dep tracking REPAIRED: objects built before now keep #deps 0, recompile them once' } else { Write-Host ('header-dep tracking STILL BROKEN: [' + $s2 + ']') } } elseif ($live) { Write-Host 'header-dep tracking OK' } } }"

cmake --build out\build\x64-Release > out\check-build.log 2>&1
rem A failed link can exit with a negative code, which "errorlevel 1" does not catch.
if not "!ERRORLEVEL!"=="0" (
    powershell -NoProfile -Command "Get-Content out\check-build.log | Select-String -Pattern 'error|FAILED' | Select-Object -First 30"
    echo BUILD FAILED
    exit /b 1
)
echo BUILD OK

rem CoATests exists only when its target is configured in this build dir; a preset without it
rem must not fail the whole check. The Tools suite below still runs.
if exist "out\build\x64-Release\bin\CoATests.exe" goto coates
echo SKIP CoATests: out\build\x64-Release\bin\CoATests.exe was not built ^(not in the default build^)
goto python

:coates
out\build\x64-Release\bin\CoATests.exe
rem A crash exits with a negative code, which "errorlevel 1" does not catch.
if not errorlevel 0 exit /b 1
if errorlevel 1 exit /b 1

:python
where python >nul 2>nul
if errorlevel 1 (
    echo python is not on PATH; the Tools/coa suite cannot run.
    exit /b 1
)
python -m unittest discover -s Tools/coa/tests -t Tools/coa
if errorlevel 1 exit /b 1
echo ALL OK

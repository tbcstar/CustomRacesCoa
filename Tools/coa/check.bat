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

cmake --build out\build\x64-Release > out\check-build.log 2>&1
if errorlevel 1 (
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

param(
    [string]$SourceRepo = 'D:\DSH-source\wowdecomp',
    [string]$Workspace  = 'D:\DSH-source\CoA-Client',
    [switch]$ForceCopy
)

$ErrorActionPreference = 'Stop'
$cmake = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = (Get-Command cmake).Source }

$copy = Join-Path $Workspace 'src\wowdecomp'
if ($ForceCopy -or -not (Test-Path (Join-Path $copy 'CMakeLists.txt'))) {
    Write-Host "copying $SourceRepo -> $copy"
    New-Item -ItemType Directory -Force -Path (Split-Path $copy) | Out-Null
    robocopy $SourceRepo $copy /E /XD .git build /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -gt 7) { throw "robocopy failed: $LASTEXITCODE" }
}

Push-Location $copy
try {
    py -3.12 -B Extensions\ASECM3\tools\generate_semantics.py
    py -3.12 -B Extensions\ASECM3\tools\generate_schema.py
    py -3.12 -B Extensions\ASECM3\tools\generate_buffer_inputs.py
    py -3.12 -B Extensions\ASECM3\tools\generate_surface_shader.py
    py -3.12 -B Extensions\ASECM3\tools\generate_distortion_shader.py
}
finally {
    Pop-Location
}

$build = Join-Path $Workspace 'build\x64'
New-Item -ItemType Directory -Force -Path $build | Out-Null
& $cmake -S $copy -B $build -G 'Visual Studio 18 2026' -A x64 -DWITH_OPTIM=OFF
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed: $LASTEXITCODE" }

& $cmake --build $build --config Release --target Wow --parallel
if ($LASTEXITCODE -ne 0) { throw "cmake build failed: $LASTEXITCODE" }

Write-Host "client written under $build\bin\Win"

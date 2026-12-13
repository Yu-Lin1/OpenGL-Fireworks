param([switch]$Run, [switch]$Headless, [string]$Toolchain)
$ErrorActionPreference = 'Stop'
if (!$Toolchain) { $Toolchain = Split-Path (Get-Command g++.exe).Source }
$previous = $env:Path
Push-Location $PSScriptRoot
try {
    $env:Path = "$Toolchain;$previous"
    $gl = if ($Headless) { 'OFF' } else { 'ON' }
    cmake -S code -B build/local -G Ninja -DCMAKE_BUILD_TYPE=Release "-DFW_GL_TEST=$gl"
    if ($LASTEXITCODE) { throw 'Configure failed' }
    cmake --build build/local --parallel 6
    if ($LASTEXITCODE) { throw 'Build failed' }
    Set-Location build/local
    ctest --output-on-failure
    if ($LASTEXITCODE) { throw 'Tests failed' }
    if ($Run) {
        & ./Fireworks.exe
        if ($LASTEXITCODE) { throw 'Preview failed' }
    }
} finally {
    Pop-Location
    $env:Path = $previous
}

# Offline Windows x64 release builds. Optional model setup is a separate step.
[CmdletBinding()]
param(
    [ValidateSet('Both','Classic','LLM')][string]$Edition = 'Both',
    [ValidateRange(1,64)][int]$Parallel = 8,
    [switch]$ModelTrials,
    [switch]$Package
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

function Build-ShiftlessEdition {
    param([string]$Folder, [string]$WithLLM)
    $build = Join-Path $root $Folder
    $trials = if ($ModelTrials -and $WithLLM -eq 'ON') { 'ON' } else { 'OFF' }
    cmake -S $root -B $build -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON "-DSHIFTLESS_WITH_LLM=$WithLLM" "-DSHIFTLESS_TEST_MODEL_TRIALS=$trials"
    if ($LASTEXITCODE) { throw "Configuration failed in $Folder" }
    cmake --build $build --parallel $Parallel
    if ($LASTEXITCODE) { throw "Compilation failed in $Folder" }
    ctest --test-dir $build --output-on-failure --no-tests=error
    if ($LASTEXITCODE) { throw "Tests failed in $Folder" }
}

if ($Edition -ne 'LLM') { Build-ShiftlessEdition 'build-classic' 'OFF' }
if ($Edition -ne 'Classic') { Build-ShiftlessEdition 'build' 'ON' }
if ($Package) { & (Join-Path $PSScriptRoot 'package.ps1') -Edition $Edition }

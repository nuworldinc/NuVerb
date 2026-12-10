# Build NuVerb for Windows (run on a Windows machine with Visual Studio 2022).
#
# Prerequisite: Visual Studio 2022 with the "Desktop development with C++"
# workload installed (provides MSVC + the Windows SDK). No other tools needed:
# JUCE is vendored next to this project in ..\JUCE.
#
# Usage (PowerShell, from this folder):
#   .\build-windows.ps1
#
# Output (Release):
#   build-windows\NuVerb_artefacts\Release\VST3\NuVerb.vst3
#   build-windows\NuVerb_artefacts\Release\Standalone\NuVerb.exe

$ErrorActionPreference = "Stop"

cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

cmake --build build-windows --config Release --target NuVerb_VST3 NuVerb_Standalone
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Write-Host ""
Write-Host "Built:"
Write-Host "  build-windows\NuVerb_artefacts\Release\VST3\NuVerb.vst3"
Write-Host "  build-windows\NuVerb_artefacts\Release\Standalone\NuVerb.exe"
Write-Host ""
Write-Host "Install the VST3 by copying the whole NuVerb.vst3 folder to:"
Write-Host "  C:\Program Files\Common Files\VST3"

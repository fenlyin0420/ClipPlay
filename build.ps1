[CmdletBinding()]
param([string]$QtRoot=$env:QT_ROOT, [string]$FFmpegRoot=$env:FFMPEG_ROOT, [string]$MinGWBin=$env:MINGW_BIN)
$ErrorActionPreference = 'Stop'
$Root = $PSScriptRoot
. "$Root/scripts/windows-build-env.ps1"
$e = Resolve-ClipPlayBuildEnv -QtRoot $QtRoot -FFmpegRoot $FFmpegRoot -MinGWBin $MinGWBin -BuildRoot "$Root/build"
cmake -B "$Root/build" -S "$Root" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ "-DQT_ROOT=$($e.QtRoot)" "-DFFMPEG_ROOT=$($e.FFmpegRoot)"
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
cmake --build "$Root/build"
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
$ffmpegBin = Join-Path $e.FFmpegRoot 'bin'
foreach ($dll in Get-ChildItem -LiteralPath $ffmpegBin -Filter '*.dll' -File) {
    Copy-Item -LiteralPath $dll.FullName -Destination "$Root/build" -Force
}
Copy-Item -LiteralPath (Join-Path $ffmpegBin 'ffmpeg.exe') -Destination "$Root/build" -Force
Write-Host "Built $Root/build/ClipPlay.exe"

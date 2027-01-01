[CmdletBinding()]
param([string]$QtRoot=$env:QT_ROOT, [string]$FFmpegRoot=$env:FFMPEG_ROOT,
      [string]$MinGWBin=$env:MINGW_BIN, [string]$OutputDir)
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
if (!$OutputDir) { $OutputDir = Join-Path $Root 'dist' }
. "$PSScriptRoot/windows-build-env.ps1"
$e = Resolve-ClipPlayBuildEnv -QtRoot $QtRoot -FFmpegRoot $FFmpegRoot -MinGWBin $MinGWBin -BuildRoot "$Root/build"
$exe = "$Root/build/ClipPlay.exe"
if (!(Test-Path -LiteralPath $exe)) { throw 'Run build.ps1 first.' }
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
Copy-Item -LiteralPath $exe -Destination $OutputDir -Force
$deployedExe = Join-Path $OutputDir 'ClipPlay.exe'
& (Join-Path $e.QtRoot 'bin/windeployqt.exe') --release --no-translations --compiler-runtime --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler $deployedExe
if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed.' }
$ffmpegBin = Join-Path $e.FFmpegRoot 'bin'
foreach ($dll in Get-ChildItem -LiteralPath $ffmpegBin -Filter '*.dll' -File) {
    Copy-Item -LiteralPath $dll.FullName -Destination $OutputDir -Force
}
Copy-Item -LiteralPath (Join-Path $ffmpegBin 'ffmpeg.exe') -Destination $OutputDir -Force
New-Item -ItemType Directory -Path (Join-Path $OutputDir 'scripts') -Force | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot/register-windows.ps1" -Destination (Join-Path $OutputDir 'scripts') -Force
Write-Host "Deployed $deployedExe"

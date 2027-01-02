# Run after build.ps1. The offscreen Qt platform never displays a desktop window.
param([string]$PreviewFixture, [string]$QtRoot=$env:QT_ROOT, [string]$FFmpegRoot=$env:FFMPEG_ROOT, [string]$MinGWBin=$env:MINGW_BIN)
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot/windows-build-env.ps1"
$e = Resolve-ClipPlayBuildEnv -QtRoot $QtRoot -FFmpegRoot $FFmpegRoot -MinGWBin $MinGWBin -BuildRoot "$Root/build"
$qt=$e.QtRoot; $mingw=$e.MinGWBin; $ffmpeg=$e.FFmpegRoot
$build = Join-Path $Root 'build'
$work = Join-Path $build 'localization-check'
New-Item -ItemType Directory $work -Force | Out-Null
$env:PATH = "$mingw;$qt\bin;$build;$env:PATH"
$env:QT_QPA_PLATFORM = 'offscreen'
$env:QT_PLUGIN_PATH = "$qt\plugins"
$env:QT_FORCE_STDERR_LOGGING = '1'

# Reuse the exact application objects from its Ninja link rule, but provide
# a test main instead of the production entry point and omit the shell icon.
$linkRule = Get-Content (Join-Path $build 'build.ninja') | Where-Object { $_ -like 'build ClipPlay.exe:*' } | Select-Object -First 1
if (-not $linkRule) { throw 'Build ClipPlay with build.ps1 first.' }
$objects = (($linkRule -split '\|', 2)[0] -split ' ' | Where-Object {
    $_ -like '*.obj' -and $_ -notlike '*/main.cpp.obj' -and $_ -notlike '*/ClipPlay.rc.obj'
} | ForEach-Object { Join-Path $build $_ })
if (-not $objects) { throw 'Could not locate ClipPlay build objects.' }
$fixture = Join-Path $work 'fixture.mp4'
$exe = Join-Path $work 'localization_test.exe'
& (Join-Path $build 'ffmpeg.exe') -hide_banner -loglevel error -y -f lavfi -i 'testsrc2=size=320x180:rate=25' -t 4 -c:v libx264 -pix_fmt yuv420p $fixture
if ($LASTEXITCODE -ne 0) { throw 'Could not generate test video.' }
$vfr = Join-Path $work 'vfr.mp4'
& (Join-Path $build 'ffmpeg.exe') -hide_banner -loglevel error -y -f lavfi -i 'testsrc2=size=320x180:rate=25' -t 2 -vf "select='not(eq(mod(n,5),1))'" -fps_mode vfr -c:v libx264 -g 5 -bf 3 -pix_fmt yuv420p $vfr
if ($LASTEXITCODE -ne 0) { throw 'VFR fixture generation failed.' }
& "$mingw\g++.exe" -std=c++17 -O2 -DUNICODE -D_UNICODE -DNOMINMAX "-I$Root\src" "-I$qt\include" "-I$qt\include\QtCore" "-I$qt\include\QtGui" "-I$qt\include\QtWidgets" "-I$ffmpeg\include" "$Root\tools\localization_test.cpp" @objects "-L$qt\lib" "-L$ffmpeg\lib" -lQt6Widgets -lQt6Gui -lQt6Core -lavformat -lavcodec -lswscale -lswresample -lavutil -lole32 -lmmdevapi -lshell32 -luser32 -lgdi32 -static-libgcc -static-libstdc++ -o $exe
if ($LASTEXITCODE -ne 0) { throw 'Failed to compile localization test.' }
if ($PreviewFixture) { & $exe $fixture $vfr $PreviewFixture } else { & $exe $fixture $vfr }
if ($LASTEXITCODE -ne 0) { throw 'Localization regression failed.' }

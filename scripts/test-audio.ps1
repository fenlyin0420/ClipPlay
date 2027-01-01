# Run after build.ps1. Audio is generated and consumed in memory; no audio is played.
param([string]$QtRoot=$env:QT_ROOT, [string]$FFmpegRoot=$env:FFMPEG_ROOT, [string]$MinGWBin=$env:MINGW_BIN)
$ErrorActionPreference='Stop'
$Root=Split-Path $PSScriptRoot -Parent
Set-Location $Root
. "$PSScriptRoot/windows-build-env.ps1"
$e = Resolve-ClipPlayBuildEnv -QtRoot $QtRoot -FFmpegRoot $FFmpegRoot -MinGWBin $MinGWBin -BuildRoot "$Root/build"
$qt=$e.QtRoot; $mingw=$e.MinGWBin; $ff=$e.FFmpegRoot
$env:PATH="$mingw;$qt\bin;$PWD\build;$env:PATH"
$env:QT_FORCE_STDERR_LOGGING='1'
$work=Join-Path $Root 'build\audio-check'
New-Item -ItemType Directory $work -Force | Out-Null
& "$mingw\g++.exe" -std=c++17 -O2 -I src tools/audio_quality_test.cpp src/ffmpeg/TimeStretch.cpp -static-libgcc -static-libstdc++ -o "$work\quality.exe"
if($LASTEXITCODE -ne 0){throw 'Audio quality test build failed.'}
& "$work\quality.exe"
if($LASTEXITCODE -ne 0){throw 'Audio quality test failed.'}
& .\build\ffmpeg.exe -hide_banner -loglevel error -y -f lavfi -i 'testsrc2=size=320x180:rate=25' -f lavfi -i 'sine=frequency=440:sample_rate=44100' -t 6 -c:v libx264 -c:a pcm_s16le "$work\fixture.mkv"
if($LASTEXITCODE -ne 0){throw 'Fixture generation failed.'}
$linkRule=Get-Content build/build.ninja | Where-Object {$_ -like 'build ClipPlay.exe:*'} | Select-Object -First 1
$objects=(($linkRule -split '\|',2)[0] -split ' ' | Where-Object {$_ -like '*.obj' -and $_ -notlike '*/main.cpp.obj' -and $_ -notlike '*/ClipPlay.rc.obj'} | ForEach-Object {Join-Path "$PWD\build" $_})
& "$mingw\g++.exe" -std=c++17 -O2 -DUNICODE -D_UNICODE -DNOMINMAX -I src "-I$qt\include" "-I$qt\include\QtCore" "-I$qt\include\QtGui" "-I$qt\include\QtWidgets" "-I$ff\include" tools/audio_pipeline_test.cpp @objects "-L$qt\lib" "-L$ff\lib" -lQt6Widgets -lQt6Gui -lQt6Core -lavformat -lavcodec -lswscale -lswresample -lavutil -lole32 -lmmdevapi -lshell32 -luser32 -lgdi32 -static-libgcc -static-libstdc++ -o "$work\pipeline.exe"
if($LASTEXITCODE -ne 0){throw 'Audio pipeline test build failed.'}
& "$work\pipeline.exe" "$work\fixture.mkv"
if($LASTEXITCODE -ne 0){throw 'Audio pipeline test failed.'}

# DVR-style fragmented MP4: the muxer groups about a second of video packets
# before the corresponding audio packets. A shared paced decoder starves PCM.
& .\build\ffmpeg.exe -hide_banner -loglevel error -y -f lavfi -i 'testsrc2=size=320x180:rate=60' -f lavfi -i 'sine=frequency=440:sample_rate=48000' -t 6 -c:v libx264 -g 60 -bf 0 -c:a aac -movflags '+frag_keyframe+empty_moov+default_base_moof' -frag_duration 1000000 -frag_interleave 0 "$work\dvr-grouped.mp4"
if($LASTEXITCODE -ne 0){throw 'DVR fixture generation failed.'}
& "$work\pipeline.exe" "$work\dvr-grouped.mp4" 5 1
if($LASTEXITCODE -ne 0){throw 'Grouped DVR audio regression failed.'}

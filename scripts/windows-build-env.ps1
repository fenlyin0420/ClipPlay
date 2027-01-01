function Resolve-ClipPlayBuildEnv {
    param([string]$QtRoot=$env:QT_ROOT, [string]$FFmpegRoot=$env:FFMPEG_ROOT,
          [string]$MinGWBin=$env:MINGW_BIN, [string]$BuildRoot)
    $cache = Join-Path $BuildRoot 'CMakeCache.txt'
    function Get-CachedValue($Name) {
        if (Test-Path -LiteralPath $cache) {
            $line = Get-Content -LiteralPath $cache | Where-Object { $_ -match "^$Name[^=]*=" } | Select-Object -First 1
            if ($line) { return ($line -split '=', 2)[1] }
        }
    }
    if (!$QtRoot) { $QtRoot = Get-CachedValue QT_ROOT }
    if (!$FFmpegRoot) { $FFmpegRoot = Get-CachedValue FFMPEG_ROOT }
    if (!$MinGWBin -and $QtRoot) {
        $tools = Join-Path (Split-Path (Split-Path $QtRoot -Parent) -Parent) 'Tools'
        if (Test-Path -LiteralPath $tools) {
            $found = Get-ChildItem -LiteralPath $tools -Directory -Filter 'mingw*' | Sort-Object Name -Descending |
                Where-Object { Test-Path (Join-Path $_.FullName 'bin/g++.exe') } | Select-Object -First 1
            if ($found) { $MinGWBin = Join-Path $found.FullName 'bin' }
        }
    }
    if (!$MinGWBin) {
        $gpp = Get-Command g++ -ErrorAction SilentlyContinue
        if ($gpp) { $MinGWBin = Split-Path $gpp.Source -Parent }
    }
    if (!$QtRoot -or !(Test-Path (Join-Path $QtRoot 'bin/qmake.exe'))) { throw 'Set QT_ROOT to your Qt MinGW installation.' }
    if (!$FFmpegRoot -or !(Test-Path (Join-Path $FFmpegRoot 'include/libavcodec/avcodec.h'))) { throw 'Set FFMPEG_ROOT to your shared FFmpeg development build.' }
    if (!$MinGWBin -or !(Test-Path (Join-Path $MinGWBin 'g++.exe'))) { throw 'Set MINGW_BIN to your matching MinGW bin directory.' }
    $paths = @($MinGWBin, (Join-Path $QtRoot 'bin'))
    foreach ($name in @('CMAKE_COMMAND','CMAKE_MAKE_PROGRAM')) {
        $tool = Get-CachedValue $name
        if ($tool -and (Test-Path -LiteralPath $tool)) { $paths += Split-Path $tool -Parent }
    }
    $env:PATH = ($paths -join ';') + ';' + $env:PATH
    return @{ QtRoot=$QtRoot; FFmpegRoot=$FFmpegRoot; MinGWBin=$MinGWBin }
}

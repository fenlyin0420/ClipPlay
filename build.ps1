# 一键配置 + 编译 + 拷贝 FFmpeg DLL
# 用法：在开发机 PowerShell 中运行  .\build.ps1
$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot

$env:PATH = "D:\Applications\QT\Tools\mingw1310_64\bin;D:\Portable Apps\CMake\bin;D:\Applications\QT\Tools\Ninja;$env:PATH"

$QT_ROOT = "D:/Applications/QT/6.8.0/mingw_64"
$FFMPEG_ROOT = "D:/Portable Apps/ffmpeg"

cmake -B "$Root/build" -S "$Root" -G Ninja -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_CXX_COMPILER=g++ `
    "-DQT_ROOT=$QT_ROOT" "-DFFMPEG_ROOT=$FFMPEG_ROOT"
if ($LASTEXITCODE -ne 0) { throw "CMake 配置失败" }

cmake --build "$Root/build"
if ($LASTEXITCODE -ne 0) { throw "编译失败" }

# FFmpeg 命令行程序还需要 avdevice、avfilter 等播放器未直接链接的库。
$dst = "$Root/build"
$ffmpegBin = Join-Path $FFMPEG_ROOT "bin"
foreach ($dll in Get-ChildItem -LiteralPath $ffmpegBin -Filter "*.dll" -File) {
    Copy-Item -LiteralPath $dll.FullName -Destination $dst -Force
}
Copy-Item -LiteralPath (Join-Path $ffmpegBin "ffmpeg.exe") -Destination $dst -Force

Write-Host "`n构建完成：$dst\VideoPlayer.exe" -ForegroundColor Green

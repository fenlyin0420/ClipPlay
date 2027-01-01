# 生成可分发目录 dist\：windeployqt 收集 Qt DLL + FFmpeg DLL + ffmpeg.exe
$ErrorActionPreference = "Stop"
$Root = Split-Path $PSScriptRoot -Parent
$exe = "$Root/build/VideoPlayer.exe"
if (-not (Test-Path $exe)) { throw "未找到 $exe，请先运行 build.ps1" }

$dist = "$Root/dist"
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item -ItemType Directory -Path $dist | Out-Null

Copy-Item $exe $dist

# Qt DLL
$windeployqt = "D:\Applications\QT\6.8.0\mingw_64\bin\windeployqt.exe"
if (Test-Path $windeployqt) {
    & $windeployqt --release --no-translations --compiler-runtime "$dist\VideoPlayer.exe"
    if ($LASTEXITCODE -ne 0) { throw "Qt 运行库部署失败" }
} else {
    Write-Warning "未找到 windeployqt，请手动拷贝 Qt DLL"
}

# FFmpeg 命令行程序需要完整的共享运行库。
$ffmpegBin = "D:\Portable Apps\ffmpeg\bin"
foreach ($dll in Get-ChildItem -LiteralPath $ffmpegBin -Filter "*.dll" -File) {
    Copy-Item -LiteralPath $dll.FullName -Destination $dist -Force
}
Copy-Item -LiteralPath (Join-Path $ffmpegBin "ffmpeg.exe") -Destination $dist -Force

Write-Host "`n部署完成：$dist" -ForegroundColor Green

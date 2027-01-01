#pragma once
#include <QString>

// 定位 ffmpeg.exe（用于无损片段导出）：
// 1. QSettings 中用户设置的路径；2. 程序目录；3. 系统 PATH；4. 常见安装位置。
namespace FfmpegPath
{
QString current();                          // 当前可用的 ffmpeg.exe 路径，未找到返回空
bool setCustom(const QString &exePath);    // 保存到 QSettings
void clearCustom();
} // namespace FfmpegPath

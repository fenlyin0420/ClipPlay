#pragma once
#include <QString>

// 按自定义路径、程序目录、系统 PATH 的顺序查找 FFmpeg。
namespace FfmpegPath
{
QString current();                        // 未找到返回空
bool setCustom(const QString &exePath);    // 保存到 QSettings
void clearCustom();
} // namespace FfmpegPath

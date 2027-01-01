#include "FfmpegPath.h"
#include <QSettings>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QProcessEnvironment>

namespace {

QString fromSettings()
{
    QSettings s;
    const QString p = s.value("ffmpeg/path").toString();
    if (!p.isEmpty() && QFileInfo::exists(p))
        return p;
    return QString();
}

QString fromApplicationDir()
{
    const QString p = QCoreApplication::applicationDirPath() + "/ffmpeg.exe";
    if (QFileInfo::exists(p))
        return p;
    return QString();
}

QString fromPathEnv()
{
    const QString pathDir = QProcessEnvironment::systemEnvironment().value("PATH");
    const QStringList dirs = pathDir.split(';', Qt::SkipEmptyParts);
    for (const QString &dir : dirs) {
        const QString candidate = QDir(dir).filePath("ffmpeg.exe");
        if (QFileInfo::exists(candidate))
            return QFileInfo(candidate).absoluteFilePath();
    }
    return QString();
}

QString fromCommonLocations()
{
    const QStringList candidates = {
        "C:/ffmpeg/bin/ffmpeg.exe",
        "D:/ffmpeg/bin/ffmpeg.exe",
        "C:/Program Files/ffmpeg/bin/ffmpeg.exe",
        "D:/Portable Apps/ffmpeg/bin/ffmpeg.exe",
        "C:/ProgramData/chocolatey/bin/ffmpeg.exe",
    };
    for (const QString &c : candidates) {
        if (QFileInfo::exists(c))
            return QFileInfo(c).absoluteFilePath();
    }
    return QString();
}

} // namespace

namespace FfmpegPath {

QString current()
{
    QString p = fromSettings();
    if (p.isEmpty())
        p = fromApplicationDir();
    if (p.isEmpty())
        p = fromPathEnv();
    if (p.isEmpty())
        p = fromCommonLocations();
    return p;
}

bool setCustom(const QString &exePath)
{
    if (exePath.isEmpty() || !QFileInfo::exists(exePath))
        return false;
    QSettings s;
    s.setValue("ffmpeg/path", QFileInfo(exePath).absoluteFilePath());
    return true;
}

void clearCustom()
{
    QSettings s;
    s.remove("ffmpeg/path");
}

} // namespace FfmpegPath

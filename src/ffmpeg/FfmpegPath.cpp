#include "FfmpegPath.h"
#include <QSettings>
#include <QCoreApplication>
#include <QFileInfo>
#include <QStandardPaths>

namespace FfmpegPath {

QString current()
{
    const QFileInfo configured(QSettings().value("ffmpeg/path").toString());
    if (configured.isFile() && configured.isExecutable())
        return configured.absoluteFilePath();

    const auto name = QStringLiteral("ffmpeg");
    const QString bundled = QStandardPaths::findExecutable(name, {QCoreApplication::applicationDirPath()});
    return bundled.isEmpty() ? QStandardPaths::findExecutable(name) : bundled;
}

bool setCustom(const QString &exePath)
{
    const QFileInfo executable(exePath);
    if (!executable.isFile() || !executable.isExecutable())
        return false;
    QSettings s;
    s.setValue("ffmpeg/path", executable.absoluteFilePath());
    return true;
}

void clearCustom()
{
    QSettings s;
    s.remove("ffmpeg/path");
}

} // namespace FfmpegPath

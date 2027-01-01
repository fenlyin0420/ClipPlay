#pragma once

#include <QIcon>

class QApplication;

namespace PlayerStyle {

enum class Theme { Dark, Light };

enum class Icon {
    Open, Video, Play, Pause, Stop, PreviousFrame, NextFrame, Volume, Muted,
    Fullscreen, ExitFullscreen, Loop, Sidebar, MarkIn, MarkOut, ClearMarks,
    Download, DownloadSelection
};

QIcon icon(Icon kind, bool onAccent = false);
Theme savedTheme();
void setTheme(QApplication &app, Theme theme);
void apply(QApplication &app);

}

#pragma once

#include <QIcon>

class QApplication;

namespace PlayerStyle {

enum class Icon {
    Open, Video, Play, Pause, Stop, PreviousFrame, NextFrame, Volume, Muted,
    Fullscreen, ExitFullscreen, Loop, Sidebar, Download
};

QIcon icon(Icon kind, bool onAccent = false);
void apply(QApplication &app);

}

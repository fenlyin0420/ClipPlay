#include "platform/PlaybackWindow.h"

struct PlaybackWindow::PlatformState {};

PlaybackWindow::PlaybackWindow(QWidget *parent) : QMainWindow(parent) {}

PlaybackWindow::~PlaybackWindow() = default;

void PlaybackWindow::setPlaybackFullscreen(bool enabled)
{
    auto state = windowState();
    state.setFlag(Qt::WindowFullScreen, enabled);
    setWindowState(state);
}

bool PlaybackWindow::nativeEvent(const QByteArray &type, void *message, qintptr *result)
{
    return QMainWindow::nativeEvent(type, message, result);
}

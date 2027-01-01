#include "platform/PlaybackWindow.h"

#include <QScopedValueRollback>
#include <windows.h>

struct PlaybackWindow::PlatformState
{
    WINDOWPLACEMENT placement{};
    bool restoringMaximized = false;
};

PlaybackWindow::PlaybackWindow(QWidget *parent)
    : QMainWindow(parent), m_platform(std::make_unique<PlatformState>())
{
}

PlaybackWindow::~PlaybackWindow() = default;

void PlaybackWindow::setPlaybackFullscreen(bool enabled)
{
    auto &placement = m_platform->placement;
    const auto handle = reinterpret_cast<HWND>(winId());
    if (enabled) {
        placement.length = 0;
        if (isMaximized()) {
            placement.length = sizeof(placement);
            if (!GetWindowPlacement(handle, &placement))
                placement.length = 0;
        }
        setWindowState(windowState() | Qt::WindowFullScreen);
        return;
    }

    const QScopedValueRollback guard(m_platform->restoringMaximized, isMaximized());
    setWindowState(windowState() & ~Qt::WindowFullScreen);
    if (m_platform->restoringMaximized && placement.length != 0)
        SetWindowPlacement(handle, &placement);
}

bool PlaybackWindow::nativeEvent(const QByteArray &type, void *message, qintptr *result)
{
    const auto *msg = static_cast<const MSG *>(message);
    if (m_platform && m_platform->restoringMaximized && msg->message == WM_WINDOWPOSCHANGING) {
        auto *position = reinterpret_cast<WINDOWPOS *>(msg->lParam);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        // Ignore the normal size that Qt applies before the maximized size.
        if (!(position->flags & SWP_NOSIZE) &&
            GetMonitorInfoW(MonitorFromWindow(msg->hwnd, MONITOR_DEFAULTTONEAREST), &monitor) &&
            (position->cx < monitor.rcWork.right - monitor.rcWork.left ||
             position->cy < monitor.rcWork.bottom - monitor.rcWork.top)) {
            position->flags |= SWP_NOMOVE | SWP_NOSIZE;
        }
    }
    return QMainWindow::nativeEvent(type, message, result);
}

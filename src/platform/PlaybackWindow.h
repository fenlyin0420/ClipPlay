#pragma once

#include <QMainWindow>
#include <memory>

class PlaybackWindow : public QMainWindow
{
public:
    explicit PlaybackWindow(QWidget *parent = nullptr);
    ~PlaybackWindow() override;

protected:
    void setPlaybackFullscreen(bool enabled);
    bool nativeEvent(const QByteArray &type, void *message, qintptr *result) override;

private:
    struct PlatformState;
    std::unique_ptr<PlatformState> m_platform;
};

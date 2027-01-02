#pragma once

#include <QSlider>
#include "Segment.h"

class QLabel;
class QTimer;
class QToolButton;

class HudScrub : public QSlider
{
    Q_OBJECT
public:
    explicit HudScrub(QWidget *parent = nullptr);
    void setDuration(double seconds);
    void setPosition(double seconds);
    void setSegments(const QList<Segment> &segments);

signals:
    void hoverMoved(double seconds, int x);
    void seekRequested(double seconds);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int valueAt(qreal x) const;
    int positionAt(double seconds) const;
    double m_duration = 0.0;
    QList<Segment> m_segments;
    int m_hoverX = -1;
};

class OverlayHud : public QWidget
{
    Q_OBJECT
public:
    explicit OverlayHud(QWidget *parent = nullptr);

    void setMediaAvailable(bool available);
    void setPlaying(bool playing);
    void setDuration(double seconds);
    void setPosition(double seconds);
    void setSegments(const QList<Segment> &segments);
    void setVolume(int volume);
    void setMuted(bool muted);
    void setRate(double rate);
    void setLoop(bool loop);
    void setFullscreen(bool fullscreen);
    void retranslateUi();
    void activity();
    HudScrub *scrubBar() const { return m_scrub; }

signals:
    void playPauseClicked();
    void stopClicked();
    void frameStepRequested(int direction);
    void seekRequested(double seconds);
    void muteToggled(bool muted);
    void volumeChanged(int volume);
    void rateChanged(double rate);
    void loopToggled(bool loop);
    void fullscreenClicked();
    void autoHideRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void showRateMenu();
    void updateFullscreenLabel();

    QToolButton *m_playBtn = nullptr;
    QToolButton *m_stopBtn = nullptr;
    QToolButton *m_prevBtn = nullptr;
    QToolButton *m_nextBtn = nullptr;
    QLabel *m_timeLabel = nullptr;
    HudScrub *m_scrub = nullptr;
    QToolButton *m_rateBtn = nullptr;
    QToolButton *m_speakerBtn = nullptr;
    QToolButton *m_loopBtn = nullptr;
    QSlider *m_volumeSlider = nullptr;
    QToolButton *m_fullscreenBtn = nullptr;
    QTimer *m_hideTimer = nullptr;
    bool m_fullscreen = false;
    bool m_playing = false;
    double m_duration = 0.0;
    double m_rate = 1.0;
};

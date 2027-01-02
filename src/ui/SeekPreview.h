#pragma once

#include <QTimer>
#include <QWidget>
#include "ffmpeg/ThumbnailThread.h"

class HudScrub;
class QLabel;
class TimelineWidget;

class SeekPreview : public QWidget
{
public:
    SeekPreview(QWidget *parent, TimelineWidget *timeline, HudScrub *scrub);
    void setSource(const QString &path);
    void dismiss();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void follow(QWidget *bar, double seconds, int x);
    void place();

    ThumbnailThread m_worker;
    QTimer m_requestTimer;
    QWidget *m_bar = nullptr;
    QLabel *m_image;
    QLabel *m_time;
    quint64 m_hover = 0;
    double m_seconds = 0;
    int m_x = 0;
};

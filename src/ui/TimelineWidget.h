#pragma once
#include <QWidget>
#include <QList>
#include "Segment.h"

// 宽幅时间线（剪辑软件风格）：
//  - 顶部时间刻度尺；
//  - 主轨道：已添加片段显示为可拖拽/可拖边调整的色块；
//  - 待定入点/出点显示为带手柄的高亮区域，手柄可拖动；
//  - 播放头贯穿尺与轨道；
//  - 空白处按下/拖动 = scrub 播放头；单击片段 = 选中；双击 = 跳转。
class TimelineWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TimelineWidget(QWidget *parent = nullptr);

    void setDuration(double seconds);
    void setPosition(double seconds);                  // 播放头（外部时钟驱动）
    void setSegments(const QList<Segment> &segs);     // 外部模型更新
    void setPending(double inPoint, double outPoint); // -1 表示无
    void setSelectedIndex(int index);                 // -1 无选中

signals:
    void hoverMoved(double seconds, int x);
    void scrubMoved(double seconds);                  // 拖动中（实时 seek）
    void scrubFinished();
    void segmentGeometryChanged(int index, double start, double end);
    void segmentSelected(int index);
    void pendingGeometryChanged(double inPoint, double outPoint);
    void segmentDoubleClicked(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum class Mode { None, Scrub, MoveSegment, ResizeSegmentIn, ResizeSegmentOut,
                      PendingIn, PendingOut };

    double posToSeconds(int x) const;
    int secondsToPos(double seconds) const;
    QRect rulerRect() const;
    QRect trackRect() const;
    QRect segmentRect(int index) const;
    Mode hitTest(const QPoint &pos, int &index) const;
    void updateCursor(const QPoint &pos);

    double m_duration = 0.0;
    double m_position = 0.0;
    QList<Segment> m_segments;
    double m_pendingIn = -1.0;
    double m_pendingOut = -1.0;
    int m_selected = -1;

    Mode m_mode = Mode::None;
    int m_modeIndex = -1;
    double m_dragGrabOffset = 0.0;  // 按下点与片段入点的差（秒）
    double m_dragStartDur = 0.0;    // 按下时的时长
    QPoint m_pressPos;
    bool m_moved = false;
    int m_hoverX = -1;
};

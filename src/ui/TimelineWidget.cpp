#include "TimelineWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QApplication>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kRulerHeight = 26;
constexpr int kEdgeZone = 7;
constexpr int kInset = 7;
constexpr double kMinimumSegmentSeconds = 0.1;

const QColor kRulerBg("#192131");
const QColor kTrackBg("#111827");
const QColor kTickText("#a6b5cd");
const QColor kPlayedOverlay("#1d2b41");
const QColor kSegFill("#234342");
const QColor kSegBorder("#65b4a5");
const QColor kSelFill("#315d5c");
const QColor kSelBorder("#a0efdc");
const QColor kPendFill(212, 160, 95, 53);
const QColor kPendBorder("#e9b981");
const QColor kPlayhead("#a9c9ff");
} // namespace

TimelineWidget::TimelineWidget(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(76);
    setMouseTracking(true);
}

void TimelineWidget::setDuration(double seconds)
{
    m_duration = std::max(0.0, seconds);
    m_hoverX = -1;
    m_mode = Mode::None;
    m_modeIndex = -1;
    setToolTip({});
    update();
}

void TimelineWidget::setPosition(double seconds)
{
    if (m_mode == Mode::Scrub)
        return; // 拖动 scrub 时以拖动值为准
    const auto position = std::clamp(seconds, 0.0, m_duration);
    if (secondsToPos(position) != secondsToPos(m_position))
        update();
    m_position = position;
}

void TimelineWidget::setSegments(const QList<Segment> &segs)
{
    m_segments = segs;
    update();
}

void TimelineWidget::setPending(double inPoint, double outPoint)
{
    m_pendingIn = inPoint;
    m_pendingOut = outPoint;
    update();
}

void TimelineWidget::setSelectedIndex(int index)
{
    m_selected = index;
    update();
}

QRect TimelineWidget::rulerRect() const
{
    return QRect(kInset, 0, width() - 2 * kInset, kRulerHeight);
}

QRect TimelineWidget::trackRect() const
{
    return QRect(kInset, kRulerHeight + 4, width() - 2 * kInset, height() - kRulerHeight - 8);
}

int TimelineWidget::secondsToPos(double seconds) const
{
    if (m_duration <= 0)
        return kInset;
    return kInset + qRound(std::clamp(seconds / m_duration, 0.0, 1.0)
                           * (width() - 2 * kInset - 1));
}

double TimelineWidget::posToSeconds(int x) const
{
    if (m_duration <= 0)
        return 0.0;
    return std::clamp(static_cast<double>(x - kInset) / std::max(1, width() - 2 * kInset - 1),
                      0.0, 1.0) * m_duration;
}

QRect TimelineWidget::segmentRect(int index) const
{
    if (index < 0 || index >= m_segments.size())
        return QRect();
    const Segment &seg = m_segments.at(index);
    const QRect tr = trackRect();
    const int x1 = secondsToPos(seg.start);
    const int x2 = secondsToPos(seg.end);
    return QRect(std::min(x1, tr.right() - 2), tr.top() + 4, std::max(3, x2 - x1 + 1),
                 tr.height() - 8);
}

TimelineWidget::Mode TimelineWidget::hitTest(const QPoint &pos, int &index) const
{
    index = -1;
    if (m_duration <= 0)
        return Mode::None;
    if (rulerRect().contains(pos))
        return Mode::Scrub;
    const QRect tr = trackRect();
    if (!tr.contains(pos))
        return Mode::None;

    // 待定入/出点手柄优先
    if (m_pendingIn >= 0) {
        const int xi = secondsToPos(m_pendingIn);
        const int xo = (m_pendingOut >= 0) ? secondsToPos(m_pendingOut) : -1;
        if (std::abs(pos.x() - xi) <= kEdgeZone)
            return Mode::PendingIn;
        if (xo >= 0 && std::abs(pos.x() - xo) <= kEdgeZone)
            return Mode::PendingOut;
    }

    // 片段：边缘=调整，内部=移动
    const auto hitSegment = [this, &pos, &index](int i) {
        const QRect r = segmentRect(i);
        if (!r.isValid() || !r.contains(pos))
            return Mode::None;
        index = i;
        const int edge = std::min(kEdgeZone, r.width() / 3);
        if (pos.x() - r.left() < edge)
            return Mode::ResizeSegmentIn;
        if (r.right() - pos.x() < edge)
            return Mode::ResizeSegmentOut;
        return Mode::MoveSegment;
    };
    if (const Mode selected = hitSegment(m_selected); selected != Mode::None)
        return selected;
    for (int i = m_segments.size() - 1; i >= 0; --i) {
        if (const Mode hit = hitSegment(i); hit != Mode::None)
            return hit;
    }
    return Mode::Scrub;
}

void TimelineWidget::updateCursor(const QPoint &pos)
{
    int idx = -1;
    const Mode m = hitTest(pos, idx);
    switch (m) {
    case Mode::ResizeSegmentIn:
    case Mode::ResizeSegmentOut:
    case Mode::PendingIn:
    case Mode::PendingOut:
        setCursor(Qt::SizeHorCursor);
        break;
    case Mode::MoveSegment:
        setCursor(Qt::SizeAllCursor);
        break;
    case Mode::Scrub:
        setCursor(Qt::PointingHandCursor);
        break;
    default:
        setCursor(Qt::ArrowCursor);
    }
}

void TimelineWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRect track = trackRect();
    const QRect ru = rulerRect();

    p.setPen(Qt::NoPen);
    p.setBrush(kTrackBg);
    p.drawRoundedRect(track, 6, 6);
    if (m_duration > 0) {
        QPainterPath clip;
        clip.addRoundedRect(track, 6, 6);
        p.save();
        p.setClipPath(clip);
        const int px = secondsToPos(m_position);
        p.fillRect(QRect(track.left(), track.top(), px - track.left(), track.height()),
                   kPlayedOverlay);
        p.restore();
    }

    p.setBrush(kRulerBg);
    p.drawRoundedRect(ru, 5, 5);

    if (m_duration > 0) {
        QFont f = p.font();
        f.setFamily("Consolas");
        p.setFont(f);
        const int labelWidth = p.fontMetrics().horizontalAdvance(formatTime(m_duration)) + 12;
        const double minStep = m_duration * labelWidth / std::max(1, ru.width());
        const double magnitude = std::pow(10.0, std::floor(std::log10(std::max(0.001, minStep))));
        const double scaled = minStep / magnitude;
        const double step = (scaled <= 1 ? 1 : scaled <= 2 ? 2 : scaled <= 5 ? 5 : 10) * magnitude;
        p.save();
        p.setClipRect(ru);
        for (double t = 0; t <= m_duration; t += step) {
            const int x = secondsToPos(t);
            p.setPen(QColor("#60708c"));
            p.drawLine(x, ru.bottom() - 6, x, ru.bottom());
            p.setPen(kTickText);
            p.drawText(QRect(x + 5, 0, labelWidth, ru.height() - 6), Qt::AlignLeft | Qt::AlignVCenter,
                       formatTime(t));
        }
        p.setPen(QColor("#3b4b65"));
        for (double t = 0; t <= m_duration; t += step / 5.0) {
            const int x = secondsToPos(t);
            p.drawLine(x, ru.bottom() - 3, x, ru.bottom());
        }
        p.restore();
    } else {
        p.setPen(kTickText);
        p.drawText(track, Qt::AlignCenter, tr("打开视频后可在这里定位和剪辑"));
    }

    const auto drawSegment = [&](int i) {
        const QRect r = segmentRect(i);
        if (!r.isValid())
            return;
        const bool sel = (i == m_selected);
        p.setBrush(sel ? kSelFill : kSegFill);
        p.setPen(QPen(sel ? kSelBorder : kSegBorder, sel ? 2 : 1));
        p.drawRoundedRect(r, 5, 5);
        if (r.width() >= 22) {
            p.setPen(sel ? kSelBorder : QColor("#ddf5ee"));
            const QString label = r.width() >= 108
                ? tr("%1  ·  %2").arg(i + 1).arg(formatTime(m_segments[i].duration()))
                : QString::number(i + 1);
            p.drawText(r.adjusted(6, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, label);
        }
    };
    for (int i = 0; i < m_segments.size(); ++i) {
        if (i != m_selected)
            drawSegment(i);
    }
    drawSegment(m_selected);

    // ---- 待定入/出点区域与手柄 ----
    if (m_duration > 0 && m_pendingIn >= 0) {
        const int xi = secondsToPos(m_pendingIn);
        const int xo = (m_pendingOut >= 0) ? secondsToPos(m_pendingOut) : track.right();
        QRect region(xi, track.top() + 2, std::max(2, xo - xi), track.height() - 4);
        p.setBrush(kPendFill);
        p.setPen(QPen(kPendBorder, 1, Qt::DashLine));
        p.drawRoundedRect(region, 2, 2);
        // 手柄
        p.setPen(Qt::NoPen);
        p.setBrush(kPendBorder);
        p.drawRoundedRect(QRect(xi - 3, track.top(), 6, track.height()), 2, 2);
        if (m_pendingOut >= 0)
            p.drawRoundedRect(QRect(xo - 3, track.top(), 6, track.height()), 2, 2);
    }

    // ---- 播放头 ----
    if (m_duration > 0) {
        const int x = secondsToPos(m_position);
        if (m_hoverX >= 0 && m_mode == Mode::None) {
            p.setPen(QPen(QColor("#8499b9"), 1, Qt::DashLine));
            p.drawLine(m_hoverX, 0, m_hoverX, track.bottom());
        }
        p.setPen(QPen(kPlayhead, 2));
        p.drawLine(x, ru.bottom() - 3, x, track.bottom());
        p.setPen(Qt::NoPen);
        p.setBrush(kPlayhead);
        QPolygon tri;
        tri << QPoint(x - 5, ru.bottom() - 5) << QPoint(x + 5, ru.bottom() - 5)
            << QPoint(x, ru.bottom() + 2);
        p.drawPolygon(tri);
    }
}

void TimelineWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_duration <= 0) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->position().toPoint();
    m_pressPos = pos;
    m_moved = false;
    m_mode = hitTest(pos, m_modeIndex);
    m_dragGrabOffset = 0.0;
    m_dragStartDur = 0.0;

    if (m_mode == Mode::MoveSegment && m_modeIndex >= 0) {
        m_dragGrabOffset = posToSeconds(pos.x()) - m_segments[m_modeIndex].start;
        m_dragStartDur = m_segments[m_modeIndex].duration();
        emit segmentSelected(m_modeIndex);
    } else if ((m_mode == Mode::ResizeSegmentIn || m_mode == Mode::ResizeSegmentOut) &&
               m_modeIndex >= 0) {
        emit segmentSelected(m_modeIndex);
    } else if (m_mode == Mode::Scrub) {
        m_position = posToSeconds(pos.x());
        emit scrubMoved(m_position);
    }
    update();
}

void TimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint pos = event->position().toPoint();
    if (m_mode == Mode::None) {
        updateCursor(pos);
        if (m_duration > 0) {
            const double time = posToSeconds(pos.x());
            m_hoverX = secondsToPos(time);
            setToolTip(formatTime(time));
            update();
        }
        QWidget::mouseMoveEvent(event);
        return;
    }

    if ((pos - m_pressPos).manhattanLength() >= QApplication::startDragDistance())
        m_moved = true;
    if (!m_moved && m_mode != Mode::Scrub)
        return;

    const double t = posToSeconds(pos.x());
    switch (m_mode) {
    case Mode::Scrub:
        m_position = t;
        emit scrubMoved(t);
        break;
    case Mode::MoveSegment:
        if (m_modeIndex >= 0 && m_modeIndex < m_segments.size()) {
            Segment &seg = m_segments[m_modeIndex];
            const double dur = m_dragStartDur;
            double start = std::clamp(t - m_dragGrabOffset, 0.0, std::max(0.0, m_duration - dur));
            seg.start = start;
            seg.end = start + dur;
            emit segmentGeometryChanged(m_modeIndex, seg.start, seg.end);
        }
        break;
    case Mode::ResizeSegmentIn:
        if (m_modeIndex >= 0 && m_modeIndex < m_segments.size()) {
            Segment &seg = m_segments[m_modeIndex];
            const double minimum = std::min(kMinimumSegmentSeconds, seg.duration());
            seg.start = std::clamp(t, 0.0, seg.end - minimum);
            emit segmentGeometryChanged(m_modeIndex, seg.start, seg.end);
        }
        break;
    case Mode::ResizeSegmentOut:
        if (m_modeIndex >= 0 && m_modeIndex < m_segments.size()) {
            Segment &seg = m_segments[m_modeIndex];
            const double minimum = std::min(kMinimumSegmentSeconds, seg.duration());
            seg.end = std::clamp(t, std::min(m_duration, seg.start + minimum), m_duration);
            emit segmentGeometryChanged(m_modeIndex, seg.start, seg.end);
        }
        break;
    case Mode::PendingIn: {
        double out = (m_pendingOut >= 0) ? m_pendingOut : m_duration;
        m_pendingIn = std::clamp(t, 0.0, std::max(0.0, out - kMinimumSegmentSeconds));
        emit pendingGeometryChanged(m_pendingIn, m_pendingOut);
        break;
    }
    case Mode::PendingOut: {
        double in = (m_pendingIn >= 0) ? m_pendingIn : 0.0;
        m_pendingOut = std::clamp(t, std::min(m_duration, in + kMinimumSegmentSeconds), m_duration);
        emit pendingGeometryChanged(m_pendingIn, m_pendingOut);
        break;
    }
    default:
        break;
    }
    update();
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    if (m_mode == Mode::Scrub) {
        const double position = posToSeconds(event->position().toPoint().x());
        if (position != m_position) {
            m_position = position;
            emit scrubMoved(position);
        }
        emit scrubFinished();
    }
    m_mode = Mode::None;
    m_modeIndex = -1;
    update();
    QWidget::mouseReleaseEvent(event);
}

void TimelineWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    int idx = -1;
    hitTest(event->position().toPoint(), idx);
    if (event->button() == Qt::LeftButton && idx >= 0)
        emit segmentDoubleClicked(idx);
    QWidget::mouseDoubleClickEvent(event);
}

void TimelineWidget::leaveEvent(QEvent *)
{
    m_hoverX = -1;
    unsetCursor();
    setToolTip(QString());
    update();
}

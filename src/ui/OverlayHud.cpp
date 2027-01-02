#include "OverlayHud.h"
#include "PlayerStyle.h"

#include <QApplication>
#include <QActionGroup>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace {
using PlayerStyle::Icon;
constexpr int kScrubInset = 7;

QToolButton *transportButton(QWidget *parent, Icon icon, bool primary = false)
{
    auto *button = new QToolButton(parent);
    button->setProperty(primary ? "primary" : "flatControl", true);
    button->setFixedSize(primary ? 38 : 28, 29);
    button->setIconSize(QSize(18, 18));
    button->setIcon(PlayerStyle::icon(icon, primary));
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

QString transportTime(double seconds, bool showHours)
{
    QString time = formatTime(seconds);
    return showHours && time.size() == 9 ? QStringLiteral("00:") + time : time;
}
}

HudScrub::HudScrub(QWidget *parent)
    : QSlider(Qt::Horizontal, parent)
{
    setRange(0, 1000000);
    setFixedHeight(20);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setProperty("flatControl", true);
    connect(this, &QSlider::valueChanged, this, [this](int value) {
        if (m_duration > 0)
            emit seekRequested(value * m_duration / maximum());
    });
}

void HudScrub::setDuration(double seconds)
{
    m_duration = std::max(0.0, seconds);
    m_hoverX = -1;
    setEnabled(m_duration > 0);
    if (m_duration > 0) {
        setSingleStep(qBound(1, qRound(std::min(1.0, 5.0 / m_duration) * maximum()),
                             maximum()));
        setPageStep(qBound(1, qRound(std::min(1.0, 30.0 / m_duration) * maximum()),
                           maximum()));
    }
    update();
}

void HudScrub::setPosition(double seconds)
{
    if (!isSliderDown()) {
        const QSignalBlocker blocker(this);
        setValue(m_duration > 0
                     ? qRound(std::clamp(seconds / m_duration, 0.0, 1.0) * maximum())
                     : 0);
    }
}

void HudScrub::setSegments(const QList<Segment> &segments)
{
    m_segments = segments;
    update();
}

int HudScrub::valueAt(qreal x) const
{
    const int span = std::max(1, width() - 2 * kScrubInset);
    return qRound(std::clamp((x - kScrubInset) / span, 0.0, 1.0) * maximum());
}

int HudScrub::positionAt(double seconds) const
{
    return kScrubInset + qRound(std::clamp(seconds / m_duration, 0.0, 1.0)
                                * (width() - 2 * kScrubInset));
}

void HudScrub::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette colors = palette();
    const QRectF track(kScrubInset, height() / 2.0 - 2, width() - 2 * kScrubInset, 4);
    p.setPen(Qt::NoPen);
    p.setBrush(colors.shadow());
    p.drawRoundedRect(track, 2, 2);
    if (!isEnabled())
        return;

    const int playhead = positionAt(m_duration * value() / maximum());
    p.setBrush(colors.highlight());
    p.drawRoundedRect(QRectF(track.left(), track.top(), playhead - track.left(), 4), 2, 2);
    p.setBrush(colors.placeholderText());
    for (const Segment &seg : m_segments) {
        const int start = positionAt(seg.start);
        p.drawRoundedRect(QRectF(start, track.top() - 5,
                                 std::max(2, positionAt(seg.end) - start), 2), 1, 1);
    }
    if (m_hoverX >= 0) {
        p.setPen(colors.windowText().color());
        p.drawLine(QPoint(m_hoverX, 5), QPoint(m_hoverX, height() - 5));
        p.setPen(Qt::NoPen);
    }
    p.setBrush(colors.windowText());
    p.drawEllipse(QPointF(playhead, track.center().y()), 4.5, 4.5);
}

void HudScrub::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    setSliderDown(true);
    setValue(valueAt(event->position().x()));
    event->accept();
}

void HudScrub::mouseMoveEvent(QMouseEvent *event)
{
    if (m_duration <= 0)
        return;
    const int value = valueAt(event->position().x());
    const double time = value * m_duration / maximum();
    m_hoverX = positionAt(time);
    if (isSliderDown())
        setValue(value);
    if (event->buttons() == Qt::NoButton)
        emit hoverMoved(time, m_hoverX);
    update();
    event->accept();
}

void HudScrub::mouseReleaseEvent(QMouseEvent *event)
{
    if (isSliderDown() && event->button() == Qt::LeftButton) {
        setValue(valueAt(event->position().x()));
        setSliderDown(false);
        event->accept();
        return;
    }
    event->ignore();
}

void HudScrub::leaveEvent(QEvent *event)
{
    m_hoverX = -1;
    update();
    QSlider::leaveEvent(event);
}

OverlayHud::OverlayHud(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("playbackHud");
    setAttribute(Qt::WA_StyledBackground);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 1, 8, 5);
    layout->setSpacing(1);

    m_scrub = new HudScrub(this);
    layout->addWidget(m_scrub);
    auto *controls = new QHBoxLayout;
    controls->setSpacing(3);
    layout->addLayout(controls);

    m_playBtn = transportButton(this, Icon::Play, true);
    m_stopBtn = transportButton(this, Icon::Stop);
    m_prevBtn = transportButton(this, Icon::PreviousFrame);
    m_nextBtn = transportButton(this, Icon::NextFrame);
    m_timeLabel = new QLabel(this);
    m_timeLabel->setObjectName("timeReadout");
    m_timeLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_timeLabel->setTextInteractionFlags(Qt::NoTextInteraction);

    m_rateBtn = new QToolButton(this);
    m_rateBtn->setCursor(Qt::PointingHandCursor);
    m_rateBtn->setFocusPolicy(Qt::TabFocus);
    m_rateBtn->setMinimumWidth(46);
    m_rateBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_speakerBtn = transportButton(this, Icon::Volume);
    m_speakerBtn->setCheckable(true);
    m_volumeSlider = new QSlider(Qt::Horizontal, this);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setSingleStep(5);
    m_volumeSlider->setMinimumWidth(44);
    m_volumeSlider->setMaximumWidth(82);
    m_loopBtn = transportButton(this, Icon::Loop);
    m_loopBtn->setCheckable(true);
    m_fullscreenBtn = transportButton(this, Icon::Fullscreen);

    controls->addWidget(m_playBtn);
    controls->addWidget(m_stopBtn);
    controls->addWidget(m_prevBtn);
    controls->addWidget(m_nextBtn);
    controls->addSpacing(6);
    controls->addWidget(m_timeLabel);
    controls->addStretch();
    controls->addWidget(m_rateBtn);
    controls->addWidget(m_speakerBtn);
    controls->addWidget(m_volumeSlider);
    controls->addWidget(m_loopBtn);
    controls->addWidget(m_fullscreenBtn);

    connect(m_scrub, &HudScrub::seekRequested, this, &OverlayHud::seekRequested);
    connect(m_playBtn, &QToolButton::clicked, this, &OverlayHud::playPauseClicked);
    connect(m_stopBtn, &QToolButton::clicked, this, &OverlayHud::stopClicked);
    connect(m_prevBtn, &QToolButton::clicked, this, [this] { emit frameStepRequested(-1); });
    connect(m_nextBtn, &QToolButton::clicked, this, [this] { emit frameStepRequested(1); });
    connect(m_rateBtn, &QToolButton::clicked, this, &OverlayHud::showRateMenu);
    connect(m_speakerBtn, &QToolButton::toggled, this, &OverlayHud::muteToggled);
    connect(m_volumeSlider, &QSlider::valueChanged, this, &OverlayHud::volumeChanged);
    connect(m_loopBtn, &QToolButton::toggled, this, &OverlayHud::loopToggled);
    connect(m_fullscreenBtn, &QToolButton::clicked, this, &OverlayHud::fullscreenClicked);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(1800);
    connect(m_hideTimer, &QTimer::timeout, this, [this] {
        if (!m_fullscreen)
            return;
        if (underMouse() || QApplication::mouseButtons() != Qt::NoButton ||
            QApplication::activePopupWidget() || QApplication::activeModalWidget()) {
            m_hideTimer->start();
        } else {
            emit autoHideRequested();
        }
    });

    installEventFilter(this);
    setMouseTracking(true);
    for (QWidget *control : findChildren<QWidget *>()) {
        control->setMouseTracking(true);
        control->installEventFilter(this);
    }
    setPosition(0);
    retranslateUi();
}

void OverlayHud::retranslateUi()
{
    const auto labelButton = [](QToolButton *button, const QString &label, const QString &tooltip = {}) {
        button->setAccessibleName(label);
        button->setToolTip(tooltip.isEmpty() ? label : tooltip);
    };
    labelButton(m_stopBtn, tr("停止并回到开头"));
    labelButton(m_prevBtn, tr("上一帧"), tr("上一帧（,）"));
    labelButton(m_nextBtn, tr("下一帧"), tr("下一帧（.）"));
    labelButton(m_loopBtn, tr("循环播放"));
    labelButton(m_rateBtn, tr("播放倍速"), tr("选择播放倍速"));
    m_scrub->setAccessibleName(tr("播放进度"));
    m_volumeSlider->setAccessibleName(tr("音量"));
    setPlaying(m_playing);
    setVolume(m_volumeSlider->value());
    setMuted(m_speakerBtn->isChecked());
    setRate(m_rate);
    updateFullscreenLabel();
}

void OverlayHud::setMediaAvailable(bool available)
{
    for (auto *button : {m_playBtn, m_stopBtn, m_prevBtn, m_nextBtn, m_fullscreenBtn})
        button->setEnabled(available);
}

void OverlayHud::setPlaying(bool playing)
{
    m_playing = playing;
    m_playBtn->setIcon(PlayerStyle::icon(playing ? Icon::Pause : Icon::Play, true));
    m_playBtn->setAccessibleName(playing ? tr("暂停") : tr("播放"));
    m_playBtn->setToolTip(playing ? tr("暂停（空格）") : tr("播放（空格）"));
}

void OverlayHud::setDuration(double seconds)
{
    m_duration = seconds;
    m_scrub->setDuration(seconds);
    m_timeLabel->ensurePolished();
    const QString endpoint = transportTime(seconds, seconds >= 3600);
    m_timeLabel->setMinimumWidth(
        m_timeLabel->fontMetrics().horizontalAdvance(endpoint + " / " + endpoint) + 4);
}

void OverlayHud::setPosition(double seconds)
{
    m_scrub->setPosition(seconds);
    const bool showHours = m_duration >= 3600 || seconds >= 3600;
    m_timeLabel->setText(QStringLiteral("%1 / %2")
                             .arg(transportTime(seconds, showHours), transportTime(m_duration, showHours)));
}

void OverlayHud::setSegments(const QList<Segment> &segments)
{
    m_scrub->setSegments(segments);
}

void OverlayHud::setVolume(int volume)
{
    const QSignalBlocker blocker(m_volumeSlider);
    m_volumeSlider->setValue(volume);
    m_volumeSlider->setToolTip(tr("音量 %1%（↑ / ↓）").arg(volume));
}

void OverlayHud::setMuted(bool muted)
{
    const QSignalBlocker blocker(m_speakerBtn);
    m_speakerBtn->setChecked(muted);
    m_speakerBtn->setIcon(PlayerStyle::icon(muted ? Icon::Muted : Icon::Volume));
    m_speakerBtn->setAccessibleName(muted ? tr("取消静音") : tr("静音"));
    m_speakerBtn->setToolTip(muted ? tr("取消静音（M）") : tr("静音（M）"));
}

void OverlayHud::setRate(double rate)
{
    m_rate = rate;
    m_rateBtn->setText(QStringLiteral("%1×").arg(rate, 0, 'f', 1));
    m_rateBtn->setAccessibleDescription(tr("当前倍速 %1").arg(m_rateBtn->text()));
}

void OverlayHud::setLoop(bool loop)
{
    const QSignalBlocker blocker(m_loopBtn);
    m_loopBtn->setChecked(loop);
}

void OverlayHud::showRateMenu()
{
    QMenu menu(this);
    auto *presets = new QActionGroup(&menu);
    for (double rate : {0.5, 0.8, 1.0, 1.2, 1.5, 2.0, 4.0, 8.0, 16.0}) {
        QAction *action = menu.addAction(rate == 1.0 ? tr("1.0×  常速")
                                                     : QStringLiteral("%1×").arg(rate, 0, 'f', 1));
        presets->addAction(action);
        action->setCheckable(true);
        action->setChecked(rate == m_rate);
        connect(action, &QAction::triggered, this, [this, rate] { emit rateChanged(rate); });
    }
    menu.addSeparator();
    QAction *custom = menu.addAction(tr("自定义倍速…"));
    const QPoint anchor = m_rateBtn->mapToGlobal(QPoint(0, -menu.sizeHint().height() - 5));
    if (menu.exec(anchor) != custom)
        return;

    QInputDialog dialog(this);
    dialog.setInputMode(QInputDialog::DoubleInput);
    dialog.setWindowTitle(tr("播放倍速"));
    dialog.setLabelText(tr("设置 0.1×–16.0× 的播放倍速"));
    dialog.setDoubleRange(0.1, 16.0);
    dialog.setDoubleDecimals(1);
    dialog.setDoubleStep(0.1);
    dialog.setDoubleValue(m_rate);
    dialog.setOkButtonText(tr("应用"));
    dialog.setCancelButtonText(tr("取消"));
    if (dialog.exec() == QDialog::Accepted)
        emit rateChanged(dialog.doubleValue());
}

void OverlayHud::setFullscreen(bool fullscreen)
{
    m_fullscreen = fullscreen;
    m_fullscreenBtn->setIcon(PlayerStyle::icon(fullscreen ? Icon::ExitFullscreen : Icon::Fullscreen));
    updateFullscreenLabel();
    m_hideTimer->stop();
    activity();
}

void OverlayHud::updateFullscreenLabel()
{
    m_fullscreenBtn->setAccessibleName(m_fullscreen ? tr("退出全屏") : tr("全屏"));
    m_fullscreenBtn->setToolTip(m_fullscreen ? tr("退出全屏（Esc）") : tr("全屏（F）"));
}

void OverlayHud::activity()
{
    show();
    if (m_fullscreen) {
        raise();
        m_hideTimer->start();
    }
}

bool OverlayHud::eventFilter(QObject *watched, QEvent *event)
{
    if (m_fullscreen && (event->type() == QEvent::MouseMove ||
                         event->type() == QEvent::MouseButtonPress ||
                         event->type() == QEvent::MouseButtonRelease ||
                         event->type() == QEvent::KeyPress))
        m_hideTimer->start();
    return QWidget::eventFilter(watched, event);
}

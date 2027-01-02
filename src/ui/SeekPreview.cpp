#include "SeekPreview.h"
#include "OverlayHud.h"
#include "TimelineWidget.h"

#include <QEvent>
#include <QLabel>
#include <QVBoxLayout>
#include <algorithm>

SeekPreview::SeekPreview(QWidget *parent, TimelineWidget *timeline, HudScrub *scrub)
    : QWidget(parent), m_image(new QLabel(this)), m_time(new QLabel(this))
{
    setObjectName("seekPreview");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet("QWidget#seekPreview { background: #15181d; border: 1px solid #565d69;"
                  " border-radius: 6px; }"
                  "QLabel { color: #f3f5f8; background: transparent; }"
                  "QLabel#seekPreviewImage { background: black; }");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 4);
    layout->setSpacing(3);
    m_image->setObjectName("seekPreviewImage");
    m_image->setFixedSize(192, 108);
    m_image->setAlignment(Qt::AlignCenter);
    m_time->setObjectName("seekPreviewTime");
    m_time->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_image);
    layout->addWidget(m_time);
    m_image->hide();
    hide();

    timeline->installEventFilter(this);
    scrub->installEventFilter(this);
    window()->installEventFilter(this);
    connect(timeline, &TimelineWidget::hoverMoved, this, [this, timeline](double seconds, int x) {
        follow(timeline, seconds, x);
    });
    connect(scrub, &HudScrub::hoverMoved, this, [this, scrub](double seconds, int x) {
        follow(scrub, seconds, x);
    });

    m_requestTimer.setSingleShot(true);
    m_requestTimer.setInterval(50);
    connect(&m_requestTimer, &QTimer::timeout, this, [this] {
        m_worker.request(m_hover, m_seconds);
    });
    connect(&m_worker, &ThumbnailThread::ready, this,
            [this](quint64 hover, double seconds, const QImage &image) {
        if (hover != m_hover || !m_bar)
            return;
        if (image.isNull() && seconds != m_seconds)
            return;
        if (image.isNull()) {
            m_image->clear();
            m_image->hide();
        } else {
            const qreal dpr = devicePixelRatioF();
            QPixmap pixmap = QPixmap::fromImage(image.scaled(m_image->size() * dpr,
                                                            Qt::KeepAspectRatio,
                                                            Qt::SmoothTransformation));
            pixmap.setDevicePixelRatio(dpr);
            m_image->setPixmap(pixmap);
            m_image->show();
        }
        m_time->setText(formatTime(seconds));
        place();
    });
}

void SeekPreview::setSource(const QString &path)
{
    dismiss();
    m_worker.setSource(path);
}

void SeekPreview::dismiss()
{
    if (!m_bar)
        return;
    m_bar = nullptr;
    ++m_hover;
    m_requestTimer.stop();
    m_worker.clearPending();
    hide();
    m_image->hide();
    m_image->clear();
}

bool SeekPreview::eventFilter(QObject *watched, QEvent *event)
{
    const QEvent::Type type = event->type();
    if ((watched == m_bar && (type == QEvent::Leave || type == QEvent::Hide ||
                             type == QEvent::MouseButtonPress || type == QEvent::Resize)) ||
        (watched == window() && (type == QEvent::WindowDeactivate || type == QEvent::Hide)))
        dismiss();
    return QWidget::eventFilter(watched, event);
}

void SeekPreview::follow(QWidget *bar, double seconds, int x)
{
    const bool newBar = m_bar != bar;
    if (newBar) {
        dismiss();
        m_bar = bar;
    }
    if ((newBar || seconds != m_seconds) && !m_requestTimer.isActive())
        m_requestTimer.start();
    m_seconds = seconds;
    m_x = x;
    if (m_image->isHidden())
        m_time->setText(formatTime(seconds));
    place();
    raise();
    show();
}

void SeekPreview::place()
{
    adjustSize();
    const QSize bounds = parentWidget()->size();
    const QPoint anchor = m_bar->mapTo(parentWidget(), QPoint(m_x, 0));
    const int x = std::clamp(anchor.x() - width() / 2, 0, std::max(0, bounds.width() - width()));
    const int above = anchor.y() - height() - 6;
    const int y = above >= 0 ? above : anchor.y() + m_bar->height() + 6;
    move(x, std::clamp(y, 0, std::max(0, bounds.height() - height())));
}

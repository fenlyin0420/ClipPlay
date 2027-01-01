#include "VideoWidget.h"
#include "PlayerStyle.h"

#include <QApplication>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWheelEvent>

VideoWidget::VideoWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(320, 180);
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    setAccessibleName(tr("视频画面"));

    m_empty = new QWidget(this);
    auto *emptyLayout = new QVBoxLayout(m_empty);
    emptyLayout->setContentsMargins(16, 8, 16, 8);
    emptyLayout->setSpacing(8);
    auto *glyph = new QLabel(m_empty);
    glyph->setObjectName("emptyGlyph");
    glyph->setPixmap(PlayerStyle::icon(PlayerStyle::Icon::Video).pixmap(QSize(36, 36), devicePixelRatioF()));
    glyph->setAlignment(Qt::AlignCenter);
    glyph->setFixedSize(58, 50);
    glyph->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *title = new QLabel(tr("打开视频"), m_empty);
    title->setObjectName("emptyTitle");
    m_emptyHint = new QLabel(tr("将本地视频拖到这里"), m_empty);
    m_emptyHint->setProperty("muted", true);
    auto *open = new QPushButton(tr("选择文件"), m_empty);
    open->setIcon(PlayerStyle::icon(PlayerStyle::Icon::Open, true));
    open->setProperty("primary", true);
    open->setToolTip(tr("打开视频（Ctrl+O）"));
    open->setCursor(Qt::PointingHandCursor);
    connect(open, &QPushButton::clicked, this, &VideoWidget::openRequested);
    emptyLayout->addWidget(glyph, 0, Qt::AlignHCenter);
    emptyLayout->addWidget(title, 0, Qt::AlignHCenter);
    emptyLayout->addWidget(m_emptyHint, 0, Qt::AlignHCenter);
    emptyLayout->addSpacing(3);
    emptyLayout->addWidget(open, 0, Qt::AlignHCenter);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_empty, 0, Qt::AlignCenter);

    m_clickTimer.setSingleShot(true);
    connect(&m_clickTimer, &QTimer::timeout, this, &VideoWidget::clicked);
}

void VideoWidget::setMediaAvailable(bool available)
{
    m_mediaAvailable = available;
    m_empty->setVisible(!available);
    m_clickTimer.stop();
    m_doubleClick = false;
}

void VideoWidget::setDropActive(bool active)
{
    m_dropActive = active;
    m_emptyHint->setText(active ? tr("松开鼠标以打开视频") : tr("将本地视频拖到这里"));
    update();
}

void VideoWidget::setImage(const QImage &image)
{
    m_image = image;
    update();
}

void VideoWidget::clearImage()
{
    setImage({});
}

void VideoWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), m_mediaAvailable ? Qt::black : QColor("#101520"));
    if (!m_image.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSize scaled = m_image.size().scaled(size(), Qt::KeepAspectRatio);
        const QRect target((width() - scaled.width()) / 2, (height() - scaled.height()) / 2,
                           scaled.width(), scaled.height());
        p.drawImage(target, m_image);
    }
    if (m_dropActive) {
        p.fillRect(rect(), QColor(93, 144, 219, 62));
        p.setPen(QPen(QColor("#a9c9ff"), 2, Qt::DashLine));
        p.drawRoundedRect(rect().adjusted(6, 6, -7, -7), 7, 7);
    }
}

void VideoWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (!m_mediaAvailable || event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    m_clickTimer.stop();
    m_doubleClick = true;
    emit doubleClicked();
    event->accept();
}

void VideoWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (!m_mediaAvailable || event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    if (m_doubleClick)
        m_doubleClick = false;
    else if (rect().contains(event->position().toPoint()))
        m_clickTimer.start(QApplication::doubleClickInterval());
    event->accept();
}

void VideoWidget::wheelEvent(QWheelEvent *event)
{
    const int delta = event->angleDelta().y();
    if (!m_mediaAvailable || delta == 0) {
        event->ignore();
        return;
    }
    emit seekOffset(delta > 0 ? 5.0 : -5.0);
    event->accept();
}

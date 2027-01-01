#include "VideoWidget.h"
#include "PlayerStyle.h"

#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

VideoWidget::VideoWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(320, 180);
    // paintEvent covers the entire widget including the empty/loading state.
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);

    m_empty = new QWidget(this);
    auto *emptyLayout = new QVBoxLayout(m_empty);
    emptyLayout->setContentsMargins(12, 6, 12, 6);
    emptyLayout->setSpacing(6);
    m_emptyGlyph = new QLabel(m_empty);
    m_emptyGlyph->setObjectName("emptyGlyph");
    m_emptyGlyph->setAlignment(Qt::AlignCenter);
    m_emptyGlyph->setFixedSize(46, 42);
    m_emptyGlyph->setAttribute(Qt::WA_TransparentForMouseEvents);
    updateEmptyGlyph();
    m_emptyTitle = new QLabel(m_empty);
    m_emptyTitle->setObjectName("emptyTitle");
    m_openButton = new QPushButton(m_empty);
    m_openButton->setIcon(PlayerStyle::icon(PlayerStyle::Icon::Open, true));
    m_openButton->setProperty("primary", true);
    m_openButton->setCursor(Qt::PointingHandCursor);
    connect(m_openButton, &QPushButton::clicked, this, &VideoWidget::openRequested);
    emptyLayout->addWidget(m_emptyGlyph, 0, Qt::AlignHCenter);
    emptyLayout->addWidget(m_emptyTitle, 0, Qt::AlignHCenter);
    emptyLayout->addSpacing(2);
    emptyLayout->addWidget(m_openButton, 0, Qt::AlignHCenter);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_empty, 0, Qt::AlignCenter);
    retranslateUi();
}

void VideoWidget::retranslateUi()
{
    setAccessibleName(tr("视频画面"));
    m_emptyTitle->setText(tr("打开视频"));
    m_openButton->setText(tr("选择文件"));
    m_openButton->setToolTip(tr("打开视频（Ctrl+O）"));
}

void VideoWidget::setMediaAvailable(bool available)
{
    m_mediaAvailable = available;
    m_empty->setVisible(!available);
    m_lastClick.invalidate();
    m_doubleClick = false;
}

void VideoWidget::setDropActive(bool active)
{
    m_dropActive = active;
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

void VideoWidget::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_emptyGlyph)
        updateEmptyGlyph();
}

void VideoWidget::updateEmptyGlyph()
{
    m_emptyGlyph->setPixmap(PlayerStyle::icon(PlayerStyle::Icon::Video)
                                .pixmap(QSize(30, 30), devicePixelRatioF()));
}

void VideoWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), m_mediaAvailable ? QBrush(Qt::black) : palette().base());
    if (!m_image.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSize scaled = m_image.size().scaled(size(), Qt::KeepAspectRatio);
        const QRect target((width() - scaled.width()) / 2, (height() - scaled.height()) / 2,
                           scaled.width(), scaled.height());
        p.drawImage(target, m_image);
    }
    if (m_dropActive) {
        QColor overlay = palette().highlight().color();
        overlay.setAlpha(42);
        p.fillRect(rect(), overlay);
        p.setPen(QPen(palette().highlight(), 2, Qt::DashLine));
        p.drawRoundedRect(rect().adjusted(5, 5, -6, -6), 4, 4);
    }
}

void VideoWidget::mousePressEvent(QMouseEvent *event)
{
    if (m_mediaAvailable && event->button() == Qt::LeftButton) {
        m_doubleClick = false;
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void VideoWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (!m_mediaAvailable || event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    const bool restorePlayback = m_lastClick.isValid() &&
                                 m_lastClick.elapsed() <= QApplication::doubleClickInterval();
    m_lastClick.invalidate();
    m_doubleClick = true;
    emit doubleClicked(restorePlayback);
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
    else if (rect().contains(event->position().toPoint())) {
        m_lastClick.start();
        emit clicked();
    }
    event->accept();
}

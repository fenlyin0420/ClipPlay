#pragma once
#include <QWidget>
#include <QImage>
#include <QElapsedTimer>

class QLabel;
class QPushButton;

// 视频画面显示：保持宽高比居中缩放，黑色背景。
// 双击切换全屏。
class VideoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit VideoWidget(QWidget *parent = nullptr);

    void setImage(const QImage &image);
    void clearImage();
    bool hasImage() const { return !m_image.isNull(); }
    void setMediaAvailable(bool available);
    void setDropActive(bool active);
    void retranslateUi();

signals:
    void doubleClicked(bool restorePlayback);
    void clicked();                       // 单击 = 播放/暂停切换
    void openRequested();

protected:
    void changeEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void updateEmptyGlyph();
    QImage m_image;
    QWidget *m_empty = nullptr;
    QLabel *m_emptyGlyph = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QPushButton *m_openButton = nullptr;
    QElapsedTimer m_lastClick;
    bool m_mediaAvailable = false;
    bool m_dropActive = false;
    bool m_doubleClick = false;
};

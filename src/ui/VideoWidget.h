#pragma once
#include <QWidget>
#include <QImage>
#include <QTimer>

class QLabel;

// 视频画面显示：保持宽高比居中缩放，黑色背景。
// 双击切换全屏；滚轮微调进度（±5 秒）。
class VideoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit VideoWidget(QWidget *parent = nullptr);

    void setImage(const QImage &image);
    void clearImage();
    void setMediaAvailable(bool available);
    void setDropActive(bool active);

signals:
    void doubleClicked();
    void seekOffset(double deltaSeconds); // 滚轮微调
    void clicked();                       // 单击 = 播放/暂停切换
    void openRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QImage m_image;
    QWidget *m_empty = nullptr;
    QLabel *m_emptyHint = nullptr;
    QTimer m_clickTimer;
    bool m_mediaAvailable = false;
    bool m_dropActive = false;
    bool m_doubleClick = false;
};

#pragma once

#include <QImage>
#include <QMutex>
#include <QThread>
#include <QWaitCondition>
#include <atomic>
#include <optional>

class ThumbnailThread : public QThread
{
    Q_OBJECT
public:
    ~ThumbnailThread() override;
    void setSource(const QString &path);
    void request(quint64 hover, double seconds);
    void clearPending();

signals:
    void ready(quint64 hover, double seconds, const QImage &frame);

protected:
    void run() override;

private:
    struct Request {
        quint64 hover;
        double seconds;
    };

    QMutex m_mutex;
    QWaitCondition m_wake;
    QString m_path;
    std::optional<Request> m_pending;
    std::atomic<quint64> m_sourceRevision{0};
    bool m_stopping = false;
};

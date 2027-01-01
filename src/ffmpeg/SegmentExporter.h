#pragma once
#include <QObject>
#include <QString>
#include <QList>
#include <thread>
#include <atomic>
#include <utility>
#include "Segment.h"

// 无损片段导出器：调用 ffmpeg.exe 以流复制（-c copy）方式导出片段，
// 不重新编码。支持一次导出多个片段，可选合并为单个文件（concat 流复制）。
// 导出在后台线程执行，通过信号回报进度。
class SegmentExporter : public QObject
{
    Q_OBJECT
public:
    struct Options
    {
        QString inputPath;
        QString outDir;
        QString container = "same"; // same | mp4 | mkv | ts
        bool merge = false;         // 多片段合并为一个文件
        QString namePattern = "{name}_part{index}"; // {name} {index} {start} {end}
    };

    explicit SegmentExporter(QObject *parent = nullptr);
    ~SegmentExporter() override;

    // 异步导出；同一时间只允许一个导出任务。
    void exportSegments(const QList<Segment> &segments, const Options &opts);
    bool isRunning() const { return m_running.load(); }

signals:
    void progress(int segmentIndex, int totalSegments, double fraction);
    void logLine(const QString &line);
    void finished(bool ok, const QString &message);

private:
    std::pair<bool, QString> doExport(const QList<Segment> &segments, const Options &opts);
    bool runFfmpeg(const QStringList &args, double totalDuration,
                   int segIndex, int totalSegs, QString *errOut);
    static QString makeOutputPath(const QString &outDir, const QString &pattern,
                                  const QString &baseName, int index,
                                  const Segment &seg, const QString &ext);
    static QString timeToken(double seconds);

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_cancelRequested{false};
    std::thread m_worker;
};

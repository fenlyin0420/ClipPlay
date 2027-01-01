#include "SegmentExporter.h"
#include "FfmpegPath.h"

#include <QProcess>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>
#include <QTemporaryFile>
#include <QRegularExpression>
#include <cmath>

SegmentExporter::SegmentExporter(QObject *parent)
    : QObject(parent)
{
}

SegmentExporter::~SegmentExporter()
{
    m_cancelRequested.store(true);
    if (m_worker.joinable())
        m_worker.join();
}

QString SegmentExporter::timeToken(double seconds)
{
    if (seconds < 0)
        seconds = 0;
    const int totalMs = static_cast<int>(std::llround(seconds * 1000.0));
    const int ms = totalMs % 1000;
    const int totalSec = totalMs / 1000;
    const int s = totalSec % 60;
    const int totalMin = totalSec / 60;
    const int m = totalMin % 60;
    const int h = totalMin / 60;
    return QString("%1%2%3-%4%5")
        .arg(h, 2, 10, QChar('0'))
        .arg(m, 2, 10, QChar('0'))
        .arg(s, 2, 10, QChar('0'))
        .arg(ms, 3, 10, QChar('0'));
}

QString SegmentExporter::makeOutputPath(const QString &outDir, const QString &pattern,
                                        const QString &baseName, int index,
                                        const Segment &seg, const QString &ext)
{
    QString name = pattern;
    name.replace("{name}", baseName);
    name.replace("{index}", QString::number(index, 10).rightJustified(2, '0'));
    name.replace("{start}", timeToken(seg.start));
    name.replace("{end}", timeToken(seg.end));
    name.replace('/', "_").replace('\\', "_");
    return QDir(outDir).filePath(name + "." + ext);
}

bool SegmentExporter::runFfmpeg(const QStringList &args, double totalDuration,
                                int segIndex, int totalSegs, QString *errOut)
{
    QProcess proc;
    proc.setProgram(FfmpegPath::current());
    proc.setArguments(args);
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    proc.start();
    if (!proc.waitForStarted(5000)) {
        if (errOut)
            *errOut = tr("无法启动 ffmpeg：%1").arg(proc.errorString());
        return false;
    }

    // 轮询读取 stdout 中的 -progress 输出
    QByteArray buffer;
    bool ok = false;
    while (true) {
        if (m_cancelRequested.load()) {
            proc.kill();
            proc.waitForFinished(3000);
            if (errOut)
                *errOut = tr("已取消");
            return false;
        }

        // 后台线程没有 Qt 事件循环，由等待函数推进管道读取和进程状态。
        proc.waitForReadyRead(80);
        buffer += proc.readAllStandardOutput();
        int nl;
        while ((nl = buffer.indexOf('\n')) >= 0) {
            const QByteArray line = buffer.left(nl).trimmed();
            buffer.remove(0, nl + 1);
            if (line.startsWith("out_time_us=") || line.startsWith("out_time_ms=")) {
                const QByteArray val = line.mid(line.indexOf('=') + 1);
                // FFmpeg 的两个字段都使用微秒。
                const double sec = val.toDouble() / 1e6;
                if (totalDuration > 0 && segIndex > 0) {
                    const double frac = qBound(0.0, sec / totalDuration, 1.0);
                    emit progress(segIndex, totalSegs, frac);
                }
            }
        }

        const QProcess::ProcessState st = proc.state();
        if (st != QProcess::Running && st != QProcess::Starting) {
            ok = (proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0);
            break;
        }
    }

    if (!ok) {
        // 收集 stderr 摘要
        const QByteArray err = proc.readAllStandardOutput(); // 防止残留
        const QByteArray errText = proc.readAllStandardError();
        QString tail = QString::fromLocal8Bit(errText.right(2000)).trimmed();
        if (errOut)
            *errOut = tr("ffmpeg 执行失败（退出码 %1）\n%2")
                          .arg(proc.exitCode())
                          .arg(tail.isEmpty() ? tr("无错误输出") : tail);
        (void)err;
    }
    proc.waitForFinished(2000);
    return ok;
}

std::pair<bool, QString> SegmentExporter::doExport(const QList<Segment> &segments, const Options &opts)
{
    if (FfmpegPath::current().isEmpty())
        return {false, tr("未找到 ffmpeg.exe，请先在“文件”菜单中设置 FFmpeg 路径。")};

    const QFileInfo inInfo(opts.inputPath);
    if (!inInfo.exists())
        return {false, tr("输入文件不存在：%1").arg(opts.inputPath)};

    QString ext = opts.container.compare("same", Qt::CaseInsensitive) == 0
                      ? inInfo.suffix().toLower()
                      : opts.container.toLower();
    if (ext.isEmpty())
        ext = "mp4";

    QDir outDir(opts.outDir);
    if (!outDir.exists())
        outDir.mkpath(".");

    const QString baseName = inInfo.completeBaseName();
    const int total = segments.size();
    QStringList partFiles;

    for (int i = 0; i < total; ++i) {
        if (m_cancelRequested.load())
            return {false, tr("已取消")};
        const Segment &seg = segments.at(i);
        const QString outPath = makeOutputPath(opts.outDir, opts.namePattern,
                                               baseName, i + 1, seg, ext);
        emit logLine(tr("导出片段 %1/%2：%3 → %4")
                         .arg(i + 1)
                         .arg(total)
                         .arg(formatTime(seg.start) + " ~ " + formatTime(seg.end))
                         .arg(outPath));

        QStringList args{
            "-hide_banner", "-nostdin", "-y",
            "-progress", "pipe:1",
            "-ss", QString::number(seg.start, 'f', 3),
            "-i", opts.inputPath,
            "-t", QString::number(seg.duration(), 'f', 3),
            "-map", "0:v?", "-map", "0:a?",
            "-c", "copy",
            "-avoid_negative_ts", "make_zero",
        };
        if (ext == "mp4" || ext == "m4v" || ext == "mov")
            args << "-movflags" << "+faststart";
        args << outPath;

        QString err;
        if (!runFfmpeg(args, seg.duration(), i + 1, total, &err))
            return {false, tr("片段 %1 导出失败：%2").arg(i + 1).arg(err)};
        partFiles << outPath;
        emit progress(i + 1, total, 1.0);
    }

    qsizetype outputCount = partFiles.size();
    // 可选：合并所有片段（concat 流复制，要求编码一致）
    if (opts.merge && partFiles.size() > 1) {
        const QString mergedPath =
            QDir(opts.outDir).filePath(baseName + "_merged." + ext);
        emit logLine(tr("合并 %1 个片段 → %2").arg(partFiles.size()).arg(mergedPath));

        QTemporaryFile listFile(outDir.filePath(".videoplayer-concat-XXXXXX"));
        if (!listFile.open())
            return {false, tr("无法写入合并清单文件")};
        {
            QTextStream ts(&listFile);
            for (const QString &p : partFiles) {
                const QString path = QFileInfo(p).absoluteFilePath();
                const QString quoted = QDir::fromNativeSeparators(path).replace('\'', "'\\''");
                ts << "file '" << quoted << "'\n";
            }
            ts.flush();
            if (ts.status() != QTextStream::Ok)
                return {false, tr("无法写入合并清单文件")};
        }
        listFile.close();

        QStringList args{
            "-hide_banner", "-nostdin", "-y",
            "-f", "concat", "-safe", "0",
            "-i", listFile.fileName(),
            "-c", "copy",
        };
        if (ext == "mp4" || ext == "m4v" || ext == "mov")
            args << "-movflags" << "+faststart";
        args << mergedPath;

        QString err;
        const bool ok = runFfmpeg(args, -1, -1, total, &err);
        if (!ok)
            return {false, tr("片段已分别导出，但合并失败：%1").arg(err)};
        ++outputCount;
        emit logLine(tr("合并完成：%1").arg(mergedPath));
    }

    return {true, tr("导出完成，共 %1 个文件。\n输出目录：%2")
                      .arg(outputCount).arg(opts.outDir)};
}

void SegmentExporter::exportSegments(const QList<Segment> &segments,
                                     const Options &opts)
{
    if (m_running.load())
        return;
    if (segments.isEmpty()) {
        emit finished(false, tr("没有可导出的片段"));
        return;
    }

    if (m_worker.joinable())
        m_worker.join();
    m_cancelRequested.store(false);
    m_running.store(true);
    m_worker = std::thread([this, segments, opts] {
        const auto [ok, message] = doExport(segments, opts);
        m_running.store(false);
        emit finished(ok, message);
    });
}

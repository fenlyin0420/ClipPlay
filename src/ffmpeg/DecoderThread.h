#pragma once
#include <QThread>
#include <QElapsedTimer>
#include <QImage>
#include <QMutex>
#include <QWaitCondition>
#include <QString>
#include <QList>
#include <atomic>
#include <deque>
#include <memory>
#include <optional>
#include <thread>
#include <vector>
#include <cmath>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/channel_layout.h>
#include <libavutil/mathematics.h>
#include <libavutil/error.h>
}

#include "AudioRing.h"
#include "TimeStretch.h"

struct DecodedFrame
{
    QImage image;
    double pts = 0.0; // 秒
};

struct AudioPlayback
{
    int64_t frame;
    uint64_t generation;
    bool playing;
};

// FFmpeg 解码线程：解复用 + 视频/音频解码。
// 视频帧（RGB32 QImage + pts）进入有界队列，GUI 按媒体时钟取用；
// 音频重采样为 48k/s16/立体声，经 TimeStretch 变速不变调后推入 AudioRing。
class DecoderThread : public QThread
{
    Q_OBJECT
public:
    explicit DecoderThread(QObject *parent = nullptr);
    ~DecoderThread() override;

    // 同步打开媒体（须在 start() 之前、GUI 线程调用）。失败返回 false。
    bool open(const QString &path, QString *errMsg = nullptr);
    // 停止线程并释放全部资源（可在 GUI 线程调用）。
    void closeMedia();
    bool isOpen() const { return m_fmt != nullptr; }

    // Decode the initial preview while the playback clock and audio stay paused.
    // Call only after open(), before starting the decoder thread.
    void startWithPreview();
    void setPaused(bool paused);
    void setRate(double rate);          // 播放倍速 0.1 ~ 16
    void requestFrameStep(double basePts, int direction, quint64 requestId);
    void requestSeek(double ptsSec);    // 线程安全，异步生效
    double position();
    AudioPlayback audioPlayback();
    bool hasEnded() const { return m_ended.load(); }

    double duration() const { return m_duration; }
    QSize videoSize() const { return m_videoSize; }
    QString videoCodecInfo() const { return m_videoCodecInfo; }
    QString audioCodecInfo() const { return m_audioCodecInfo; }
    double fps() const { return m_fps; }
    bool hasAudio() const { return m_audioIdx >= 0; }
    bool hasVideo() const { return m_videoIdx >= 0; }

    void setAudioRing(AudioRing *ring); // open() 之前设置
    void setAudioEnabled(bool enabled); // 音频输出不可用时置 false（跳过推音频，避免背压死锁）

    // GUI 每帧调用：弹出所有 pts <= targetPts 的帧，image/pts 返回最新一帧。
    // 返回 true 表示有帧被弹出。
    bool popFrameIfReady(double targetPts, QImage &image, double &pts);

    // 调试/监控：当前队列帧数与最近一帧 pts
    int queuedFrames();
    double lastDecodedPts();
    bool pausedState();
    // 诊断计数：视频包读取/帧推送/发送失败/接收帧
    int dbgPktsRead() const { return m_dbgPkts; }
    int dbgFramesPushed() const { return m_dbgFrames; }
    int dbgSendErr() const { return m_dbgSendErr; }
    int dbgRecvFrames() const { return m_dbgRecv; }
    int dbgQueueMax() const { return static_cast<int>(m_frameQueueMax); }
    int dbgPops() const { return m_dbgPops; }
    int dbgErase() const { return m_dbgErase; }
    int dbgDiscard() const { return m_dbgDiscard; }
    int dbgWaitSpins() const { return m_dbgWaitSpins; }
    int dbgPaceCalls() const { return m_dbgPaceCalls; }
    qint64 dbgPaceSleep() const { return m_dbgPaceSleep; }

signals:
    void frameStepCompleted(quint64 requestId, double pts);
    void playbackEnded();               // 解码到文件末尾
    void mediaError(const QString &msg);

protected:
    void run() override;

private:
    bool openCodecs(QString *errMsg);
    void closeCodecs();
    void doSeek(double ptsSec);
    void doFrameStep(double basePts, int direction, quint64 requestId);
    void decodeVideoPacket(AVPacket *pkt);
    void runAudio();
    bool audioWorkCurrent();
    bool openAudioReader();
    void resetAudio(double ptsSec, double rate);
    void decodeAudioPacket(AVPacket *pkt);
    bool queueVideoFrame();
    std::shared_ptr<DecodedFrame> convertVideoFrame(AVFrame *picture, double pts);
    std::shared_ptr<DecodedFrame> takePreviewFrame();
    void queueAudioFrame();
    void flushStretchedAudio();
    void submitPcm(const int16_t *samples, size_t frames);
    void pushAudio(const int16_t *samples, size_t frames);
    void reinitSws(AVPixelFormat srcFmt, int width, int height);
    double framePts(const AVFrame *frame, AVRational streamTimeBase, double fallbackPts) const;
    double positionAt(qint64 now) const; // 由 m_ctrlMutex 保护
    void startClockLocked();
    void maybeStartClockLocked();
    void seekLocked(double ptsSec);
    bool paceWait(double pts, double lead = 0.0);
    static QString avErr(int errnum);

    // ---- 解复用 / 解码 ----
    AVFormatContext *m_fmt = nullptr;
    QString m_path;
    int m_videoIdx = -1;
    int m_audioIdx = -1;
    AVCodecContext *m_vdec = nullptr;
    AVCodecContext *m_adec = nullptr;
    AVFormatContext *m_audioFmt = nullptr;
    AVFrame *m_audioFrame = nullptr;
    AVPacket *m_audioPkt = nullptr;
    int m_audioReadIdx = -1;
    uint64_t m_audioWorkerGeneration = 0;
    SwsContext *m_sws = nullptr;
    SwrContext *m_swr = nullptr;
    AVFrame *m_frame = nullptr;
    AVFrame *m_previewPicture = nullptr;
    AVPacket *m_pkt = nullptr;

    QSize m_videoSize;
    double m_fps = 25.0;
    double m_duration = 0.0;
    double m_startPts = 0.0;
    double m_lastVideoPts = -1.0 / 25.0;
    AVRational m_vTimeBase = {0, 1}; // 视频流时间基（frame->time_base 无效时的参照）
    QString m_videoCodecInfo;
    QString m_audioCodecInfo;
    std::atomic<bool> m_ended{false};

    // ---- 视频帧队列 ----
    QMutex m_qMutex;
    std::deque<std::shared_ptr<DecodedFrame>> m_frames;
    size_t m_frameQueueMax = 60;
    std::optional<double> m_previewTarget;
    double m_previewPts = 0.0;

    // ---- 控制状态 ----
    QMutex m_ctrlMutex;
    QWaitCondition m_ctrlCond;
    bool m_paused = true;
    std::atomic<bool> m_stop{false};
    std::atomic<double> m_seekTarget{std::nan("")};
    int m_pendingStep = 0; // protected by m_ctrlMutex
    quint64 m_pendingStepId = 0;
    double m_rate = 1.0;
    AVPixelFormat m_srcFmt = AV_PIX_FMT_NONE;

    // 解码与界面共用单调时钟。暂停、跳转和变速会更新锚点。
    QElapsedTimer m_wallTimer;
    double m_clockPts = 0.0;
    qint64 m_clockWallMs = 0;
    qint64 m_primeDeadlineMs = 0;
    bool m_clockPriming = false;
    double m_audioClockOrigin = 0.0;
    uint64_t m_audioGeneration = 0;
    bool m_resumeNeedsSeek = false;

    // ---- 音频 ----
    AudioRing *m_ring = nullptr;
    std::atomic<bool> m_audioEnabled{true};
    double m_audioStartPts = 0.0;
    std::optional<double> m_audioInputEndPts;
    int64_t m_audioOutputFrame = 0;
    TimeStretch m_stretch;
    std::vector<int16_t> m_swrBuf;
    std::vector<int16_t> m_stretchBuf;

    // 诊断计数（仅调试日志使用）
    std::atomic<int> m_dbgPkts{0};
    std::atomic<int> m_dbgFrames{0};
    std::atomic<int> m_dbgSendErr{0};
    std::atomic<int> m_dbgRecv{0};
    int m_dbgPops = 0;      // popFrameIfReady 返回 true 的次数
    int m_dbgErase = 0;     // pop 时erase掉的帧数
    std::atomic<int> m_dbgDiscard{0};
    std::atomic<int> m_dbgWaitSpins{0};
    std::atomic<int> m_dbgPaceCalls{0};
    std::atomic<qint64> m_dbgPaceSleep{0};
};

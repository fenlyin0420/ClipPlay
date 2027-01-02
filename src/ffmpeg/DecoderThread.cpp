#include "DecoderThread.h"
#include <QDeadlineTimer>
#include <algorithm>

namespace {
constexpr size_t kFrameQueueBudgetBytes = 128ull * 1024 * 1024; // 帧队列内存上限
constexpr double kVideoLeadSeconds = 0.15;
constexpr qint64 kAudioPrerollMs = 40; // device queue lead, after decoded PCM is ready
constexpr qint64 kAudioPrimeTimeoutMs = 400;
constexpr qint64 kAudioPrimeBufferMs = 80;
// DVR muxers can jitter AAC timestamps by more than 10 ms without losing samples.
constexpr double kAudioTimestampTolerance = 0.04;
constexpr qint64 kAudioReadAheadMs = 800;
constexpr size_t kAudioFrameBytes = TimeStretch::kChannels * sizeof(int16_t);
}

DecoderThread::DecoderThread(QObject *parent)
    : QThread(parent)
{
    m_wallTimer.start();
}

DecoderThread::~DecoderThread()
{
    closeMedia();
}

QString DecoderThread::avErr(int errnum)
{
    char buf[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_make_error_string(buf, sizeof(buf), errnum);
    return QString::fromUtf8(buf);
}

double DecoderThread::framePts(const AVFrame *frame, AVRational streamTimeBase, double fallbackPts) const
{
    int64_t ts = frame->best_effort_timestamp;
    AVRational tb = streamTimeBase;
    if (ts == AV_NOPTS_VALUE) {
        ts = frame->pts;
        if (frame->time_base.num > 0 && frame->time_base.den > 0)
            tb = frame->time_base;
    }
    if (ts == AV_NOPTS_VALUE)
        return fallbackPts;
    return ts * av_q2d(tb) - m_startPts;
}

void DecoderThread::setAudioRing(AudioRing *ring)
{
    m_ring = ring;
}

void DecoderThread::setAudioEnabled(bool enabled)
{
    m_audioEnabled.store(enabled);
    QMutexLocker lk(&m_ctrlMutex);
    maybeStartClockLocked();
    m_ctrlCond.wakeAll();
}

double DecoderThread::positionAt(qint64 now) const
{
    if (m_paused || m_clockPriming)
        return m_clockPts;
    return m_clockPts + std::max<qint64>(0, now - m_clockWallMs) * m_rate / 1000.0;
}

AudioPlayback DecoderThread::audioPlayback()
{
    QMutexLocker lk(&m_ctrlMutex);
    maybeStartClockLocked();
    const qint64 elapsed = (m_paused || m_clockPriming) ? 0 : m_wallTimer.elapsed() - m_clockWallMs;
    const double outputSeconds = (m_clockPts - m_audioClockOrigin) / m_rate + elapsed / 1000.0;
    return {std::llround(outputSeconds * TimeStretch::kSampleRate), m_audioGeneration,
            !m_paused && !m_clockPriming && m_audioEnabled.load()};
}

void DecoderThread::startClockLocked()
{
    m_clockWallMs = m_wallTimer.elapsed();
    m_clockPriming = !m_paused && m_audioIdx >= 0 && m_audioEnabled.load() && m_ring;
    m_primeDeadlineMs = m_clockWallMs + kAudioPrimeTimeoutMs;
}

void DecoderThread::maybeStartClockLocked()
{
    if (!m_clockPriming)
        return;
    const qint64 now = m_wallTimer.elapsed();
    const bool enabled = m_audioEnabled.load() && m_ring;
    constexpr size_t primeBytes = TimeStretch::kSampleRate * kAudioFrameBytes *
                                  kAudioPrimeBufferMs / 1000;
    if (!enabled || now >= m_primeDeadlineMs || m_ring->readable() >= primeBytes) {
        m_clockPriming = false;
        m_clockWallMs = now + (enabled ? kAudioPrerollMs : 0);
        m_ctrlCond.wakeAll();
    }
}

double DecoderThread::position()
{
    QMutexLocker lk(&m_ctrlMutex);
    maybeStartClockLocked();
    const double pts = positionAt(m_wallTimer.elapsed());
    return m_duration > 0.0 ? std::min(pts, m_duration) : pts;
}

bool DecoderThread::paceWait(double pts, double lead)
{
    QMutexLocker lk(&m_ctrlMutex);
    ++m_dbgPaceCalls;
    while (!m_stop.load() && std::isnan(m_seekTarget.load())) {
        if (m_paused) {
            m_ctrlCond.wait(&m_ctrlMutex);
            continue;
        }

        maybeStartClockLocked();
        const double remaining = pts - lead - positionAt(m_wallTimer.elapsed());
        if (remaining <= 0)
            return true;
        const auto delay = m_clockPriming ? 8 :
            static_cast<qint64>(std::ceil(remaining * 1000 / m_rate));
        m_dbgPaceSleep += delay;
        m_ctrlCond.wait(&m_ctrlMutex, QDeadlineTimer(delay, Qt::PreciseTimer));
    }
    return false;
}

void DecoderThread::pushAudio(const int16_t *samples, size_t frames)
{
    const auto *data = reinterpret_cast<const uint8_t *>(samples);
    size_t bytes = frames * kAudioFrameBytes;
    int64_t offset = m_audioOutputFrame * static_cast<int64_t>(kAudioFrameBytes);
    QMutexLocker lk(&m_ctrlMutex);
    while (bytes > 0 && !m_paused && m_audioEnabled.load() && !m_stop.load() &&
           m_audioWorkerGeneration == m_audioGeneration) {
        const size_t written = m_ring->push(data, bytes, offset);
        data += written;
        bytes -= written;
        offset += written;
        maybeStartClockLocked();
        if (bytes > 0)
            m_ctrlCond.wait(&m_ctrlMutex, 4);
    }
    m_audioOutputFrame += static_cast<int64_t>(frames);
}

bool DecoderThread::open(const QString &path, QString *errMsg)
{
    closeMedia();
    m_path = path;

    const QByteArray utf8 = path.toUtf8();
    int ret = avformat_open_input(&m_fmt, utf8.constData(), nullptr, nullptr);
    if (ret < 0) {
        if (errMsg)
            *errMsg = tr("无法打开文件：%1").arg(avErr(ret));
        return false;
    }

    ret = avformat_find_stream_info(m_fmt, nullptr);
    if (ret < 0) {
        if (errMsg)
            *errMsg = tr("无法读取媒体信息：%1").arg(avErr(ret));
        avformat_close_input(&m_fmt);
        return false;
    }

    m_videoIdx = av_find_best_stream(m_fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    m_audioIdx = av_find_best_stream(m_fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (m_videoIdx < 0) {
        if (errMsg)
            *errMsg = tr("未找到视频流");
        avformat_close_input(&m_fmt);
        return false;
    }

    if (!openCodecs(errMsg)) {
        avformat_close_input(&m_fmt);
        return false;
    }

    m_duration = (m_fmt->duration != AV_NOPTS_VALUE)
                     ? m_fmt->duration / static_cast<double>(AV_TIME_BASE)
                     : 0.0;
    m_startPts = m_fmt->start_time != AV_NOPTS_VALUE
                     ? m_fmt->start_time / static_cast<double>(AV_TIME_BASE)
                     : 0.0;

    const AVStream *vs = m_fmt->streams[m_videoIdx];
    AVRational fr = vs->avg_frame_rate;
    if (fr.num <= 0 || !std::isfinite(av_q2d(fr)) || av_q2d(fr) <= 0 || av_q2d(fr) > 240)
        fr = vs->r_frame_rate;
    if (fr.num > 0 && fr.den > 0 && std::isfinite(av_q2d(fr)) && av_q2d(fr) > 0)
        m_fps = av_q2d(fr);
    else
        m_fps = 25.0;

    return true;
}

bool DecoderThread::openCodecs(QString *errMsg)
{
    m_frame = av_frame_alloc();
    m_previewPicture = av_frame_alloc();
    m_pkt = av_packet_alloc();
    if (!m_frame || !m_previewPicture || !m_pkt) {
        if (errMsg)
            *errMsg = tr("内存分配失败");
        return false;
    }

    // ---- 视频解码器 ----
    const AVStream *vs = m_fmt->streams[m_videoIdx];
    const AVCodec *vcodec = avcodec_find_decoder(vs->codecpar->codec_id);
    if (!vcodec) {
        if (errMsg)
            *errMsg = tr("未找到视频解码器：%1")
                           .arg(QString::fromUtf8(avcodec_get_name(vs->codecpar->codec_id)));
        return false;
    }
    m_vdec = avcodec_alloc_context3(nullptr);
    avcodec_parameters_to_context(m_vdec, vs->codecpar);
    // 显式设置时间基（parameters_to_context 后可能仍为 0/1）
    AVRational vtb = vs->time_base;
    if (vtb.num <= 0)
        vtb = AVRational{1, 25};
    m_vdec->time_base = vtb;
    m_vdec->pkt_timebase = vtb;
    m_vTimeBase = vtb;
    m_vdec->thread_count = 0; // auto
    m_vdec->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
    if (avcodec_open2(m_vdec, vcodec, nullptr) < 0) {
        if (errMsg)
            *errMsg = tr("视频解码器打开失败");
        return false;
    }
    m_videoCodecInfo = QString::fromUtf8(vcodec->long_name);
    m_videoSize = QSize(vs->codecpar->width, vs->codecpar->height);
    reinitSws(static_cast<AVPixelFormat>(vs->codecpar->format),
              vs->codecpar->width, vs->codecpar->height);

    // ---- 音频解码器 ----
    if (m_audioIdx >= 0) {
        const AVStream *as = m_fmt->streams[m_audioIdx];
        const AVCodec *acodec = avcodec_find_decoder(as->codecpar->codec_id);
        if (acodec) {
            m_adec = avcodec_alloc_context3(nullptr);
            avcodec_parameters_to_context(m_adec, as->codecpar);
            if (as->time_base.num > 0)
                m_adec->time_base = as->time_base;
            m_adec->pkt_timebase = as->time_base;
            if (avcodec_open2(m_adec, acodec, nullptr) == 0) {
                m_audioCodecInfo = QString::fromUtf8(acodec->long_name);

                AVChannelLayout outLayout;
                av_channel_layout_default(&outLayout, TimeStretch::kChannels);
                const AVChannelLayout *inLayout = &m_adec->ch_layout;
                if (inLayout->nb_channels == 0) {
                    static AVChannelLayout fallback;
                    const int nb = as->codecpar->ch_layout.nb_channels > 0
                                       ? as->codecpar->ch_layout.nb_channels
                                       : 2;
                    av_channel_layout_default(&fallback, nb);
                    inLayout = &fallback;
                }
                int ret = swr_alloc_set_opts2(
                    &m_swr,
                    &outLayout, AV_SAMPLE_FMT_S16, TimeStretch::kSampleRate,
                    inLayout, m_adec->sample_fmt, m_adec->sample_rate,
                    0, nullptr);
                if (ret == 0 && swr_init(m_swr) < 0) {
                    swr_free(&m_swr);
                    m_swr = nullptr;
                }
                if (!m_swr) {
                    // 重采样初始化失败：放弃音频
                    avcodec_free_context(&m_adec);
                    m_adec = nullptr;
                    m_audioIdx = -1;
                }
            } else {
                avcodec_free_context(&m_adec);
                m_adec = nullptr;
                m_audioIdx = -1;
            }
        } else {
            m_audioIdx = -1;
        }
    }

    if (m_audioIdx >= 0 && !openAudioReader()) {
        if (m_audioFmt) avformat_close_input(&m_audioFmt);
        if (m_audioPkt) av_packet_free(&m_audioPkt);
        if (m_audioFrame) av_frame_free(&m_audioFrame);
        if (m_swr) swr_free(&m_swr);
        if (m_adec) avcodec_free_context(&m_adec);
        m_audioIdx = m_audioReadIdx = -1;
    }
    if (m_audioIdx >= 0)
        m_fmt->streams[m_audioIdx]->discard = AVDISCARD_ALL;
    return true;
}

bool DecoderThread::openAudioReader()
{
    const QByteArray utf8 = m_path.toUtf8();
    if (avformat_open_input(&m_audioFmt, utf8.constData(), nullptr, nullptr) < 0)
        return false;
    // Most containers already expose the stream table from open_input.
    if (m_audioIdx >= static_cast<int>(m_audioFmt->nb_streams) &&
        avformat_find_stream_info(m_audioFmt, nullptr) < 0)
        return false;
    if (m_audioIdx >= static_cast<int>(m_audioFmt->nb_streams) ||
        m_audioFmt->streams[m_audioIdx]->codecpar->codec_type != AVMEDIA_TYPE_AUDIO)
        return false;
    m_audioReadIdx = m_audioIdx;
    for (unsigned i = 0; i < m_audioFmt->nb_streams; ++i)
        if (static_cast<int>(i) != m_audioReadIdx)
            m_audioFmt->streams[i]->discard = AVDISCARD_ALL;
    m_audioPkt = av_packet_alloc();
    m_audioFrame = av_frame_alloc();
    return m_audioPkt && m_audioFrame;
}

void DecoderThread::closeCodecs()
{
    {
        QMutexLocker lk(&m_qMutex);
        m_frames.clear();
    }
    if (m_sws) { sws_freeContext(m_sws); m_sws = nullptr; }
    if (m_swr) { swr_free(&m_swr); }
    if (m_vdec) { avcodec_free_context(&m_vdec); }
    if (m_adec) { avcodec_free_context(&m_adec); }
    if (m_audioFmt) avformat_close_input(&m_audioFmt);
    if (m_audioPkt) av_packet_free(&m_audioPkt);
    if (m_audioFrame) av_frame_free(&m_audioFrame);
    m_audioReadIdx = -1;
    if (m_frame) { av_frame_free(&m_frame); }
    if (m_previewPicture) { av_frame_free(&m_previewPicture); }
    if (m_pkt) { av_packet_free(&m_pkt); }
}

void DecoderThread::closeMedia()
{
    if (isRunning()) {
        {
            QMutexLocker lk(&m_ctrlMutex);
            m_stop.store(true);
        }
        m_ctrlCond.wakeAll();
        wait();
    }
    {
        QMutexLocker lk(&m_ctrlMutex);
        m_stop.store(false);
        m_paused = true;
        m_clockPts = 0.0;
        m_clockWallMs = m_wallTimer.elapsed();
        m_clockPriming = false;
        m_audioClockOrigin = 0.0;
        m_resumeNeedsSeek = false;
        if (m_ring)
            m_ring->reset(++m_audioGeneration);
    }
    m_seekTarget.store(std::nan(""));
    m_pendingStep = 0;
    m_pendingStepId = 0;
    if (m_fmt) {
        avformat_close_input(&m_fmt);
        m_fmt = nullptr;
    }
    closeCodecs();
    m_videoIdx = m_audioIdx = -1;
    m_videoSize = QSize();
    m_duration = 0.0;
    m_ended.store(false);
    m_previewTarget.reset();
    m_lastVideoPts = 0.0;
    m_audioStartPts = 0.0;
    m_audioInputEndPts.reset();
    m_audioOutputFrame = 0;
    m_stretch.reset();
}

void DecoderThread::startWithPreview()
{
    Q_ASSERT(!isRunning());
    m_previewTarget = 0.0;
    start();
}

void DecoderThread::setPaused(bool paused)
{
    {
        QMutexLocker lk(&m_ctrlMutex);
        if (m_paused == paused)
            return;
        const qint64 now = m_wallTimer.elapsed();
        m_clockPts = positionAt(now);
        if (m_duration > 0.0)
            m_clockPts = std::min(m_clockPts, m_duration);
        m_paused = paused;
        if (paused)
            m_resumeNeedsSeek = m_audioIdx >= 0 && m_audioEnabled.load();
        if (!paused && m_resumeNeedsSeek)
            seekLocked(m_clockPts);
        else
            startClockLocked();
    }
    m_ctrlCond.wakeAll();
}

void DecoderThread::setRate(double rate)
{
    if (!std::isfinite(rate) || rate <= 0)
        rate = 1.0;
    rate = std::clamp(rate, 0.1, 16.0);
    {
        QMutexLocker lk(&m_ctrlMutex);
        if (m_rate == rate)
            return;
        const double pts = positionAt(m_wallTimer.elapsed());
        m_rate = rate;
        if (isRunning())
            seekLocked(m_duration > 0.0 ? std::min(pts, m_duration) : pts);
    }
    m_ctrlCond.wakeAll();
}

void DecoderThread::requestSeek(double ptsSec)
{
    {
        QMutexLocker lk(&m_ctrlMutex);
        seekLocked(std::max(0.0, ptsSec));
    }
    m_ctrlCond.wakeAll();
}

void DecoderThread::requestFrameStep(double basePts, int direction, quint64 requestId)
{
    if (!direction)
        return;
    {
        QMutexLocker lk(&m_ctrlMutex);
        seekLocked(std::max(0.0, basePts));
        m_pendingStep = direction > 0 ? 1 : -1;
        m_pendingStepId = requestId;
        // Even silent videos must seek on resume: the stepping decoder may
        // have consumed a frame after the selected presentation timestamp.
        m_resumeNeedsSeek = true;
    }
    m_ctrlCond.wakeAll();
}

void DecoderThread::seekLocked(double ptsSec)
{
    m_pendingStep = 0;
    m_pendingStepId = 0;
    m_clockPts = ptsSec;
    m_audioClockOrigin = ptsSec;
    m_resumeNeedsSeek = m_paused && m_audioIdx >= 0 && m_audioEnabled.load();
    startClockLocked();
    m_seekTarget.store(ptsSec);
    m_ended.store(false);
    if (m_ring)
        m_ring->reset(++m_audioGeneration);
    QMutexLocker lk(&m_qMutex);
    m_frames.clear();
}

void DecoderThread::reinitSws(AVPixelFormat srcFmt, int width, int height)
{
    if (width <= 0 || height <= 0)
        return;
    if (m_sws) {
        sws_freeContext(m_sws);
        m_sws = nullptr;
    }
    m_sws = sws_getContext(width, height, srcFmt,
                           width, height, AV_PIX_FMT_BGRA,
                           SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (m_sws) {
        m_srcFmt = srcFmt;
        m_videoSize = QSize(width, height);
        m_frameQueueMax = std::clamp<size_t>(
            kFrameQueueBudgetBytes / std::max<size_t>(1, static_cast<size_t>(width) * height * 4),
            4, 120);
    }
}

void DecoderThread::decodeVideoPacket(AVPacket *pkt)
{
    ++m_dbgPkts;
    if (avcodec_send_packet(m_vdec, pkt) < 0) {
        ++m_dbgSendErr;
        return;
    }
    while (avcodec_receive_frame(m_vdec, m_frame) == 0) {
        ++m_dbgRecv;
        if (!queueVideoFrame())
            break;
    }
}

bool DecoderThread::queueVideoFrame()
{
    const double pts = framePts(m_frame, m_vTimeBase, m_lastVideoPts + 1.0 / m_fps);
    m_lastVideoPts = pts;

    // 跳转到关键帧后解码到目标位置，保留目标之前最近的一帧供暂停预览。
    const bool preview = m_previewTarget.has_value();
    if (!preview && !paceWait(pts, kVideoLeadSeconds)) {
        ++m_dbgDiscard;
        return false;
    }
    if (m_stop.load() || !std::isnan(m_seekTarget.load()))
        return false;

    if (preview && pts < *m_previewTarget) {
        // 只保留源帧引用，跳过关键帧和目标之间的 RGB 转换。
        av_frame_unref(m_previewPicture);
        av_frame_move_ref(m_previewPicture, m_frame);
        m_previewPts = pts;
        return true;
    }
    auto previous = preview ? takePreviewFrame() : nullptr;
    auto frame = convertVideoFrame(m_frame, pts);
    if (!frame && !previous)
        return true;

    QMutexLocker control(&m_ctrlMutex);
    while (!m_stop.load() && std::isnan(m_seekTarget.load())) {
        {
            QMutexLocker queue(&m_qMutex);
            if (m_frames.size() < m_frameQueueMax) {
                if (previous)
                    m_frames.push_back(std::move(previous));
                if (frame)
                    m_frames.push_back(std::move(frame));
                ++m_dbgFrames;
                return true;
            }
        }
        ++m_dbgWaitSpins;
        m_ctrlCond.wait(&m_ctrlMutex, 8);
    }
    ++m_dbgDiscard;
    return false;
}

std::shared_ptr<DecodedFrame> DecoderThread::convertVideoFrame(AVFrame *picture, double pts)
{
    const auto format = static_cast<AVPixelFormat>(picture->format);
    if (!m_sws || picture->width != m_videoSize.width() ||
        picture->height != m_videoSize.height() || format != m_srcFmt) {
        reinitSws(format, picture->width, picture->height);
        if (!m_sws)
            return nullptr;
    }

    auto frame = std::make_shared<DecodedFrame>();
    frame->image = QImage(m_videoSize, QImage::Format_ARGB32);
    if (frame->image.isNull())
        return nullptr;

    // Write directly into the owned QImage: avoid allocating and copying
    // another full-resolution BGRA buffer for every decoded frame.
    uint8_t *dst[4] = {frame->image.bits(), nullptr, nullptr, nullptr};
    int stride[4] = {static_cast<int>(frame->image.bytesPerLine()), 0, 0, 0};
    if (sws_scale(m_sws, picture->data, picture->linesize, 0, picture->height, dst, stride) <= 0)
        return nullptr;
    frame->pts = pts;
    return frame;
}

std::shared_ptr<DecodedFrame> DecoderThread::takePreviewFrame()
{
    m_previewTarget.reset();
    if (!m_previewPicture->data[0])
        return nullptr;
    auto frame = convertVideoFrame(m_previewPicture, m_previewPts);
    av_frame_unref(m_previewPicture);
    return frame;
}

bool DecoderThread::audioWorkCurrent()
{
    QMutexLocker lk(&m_ctrlMutex);
    return !m_stop.load() && !m_paused && m_audioEnabled.load() &&
           m_audioWorkerGeneration == m_audioGeneration;
}

void DecoderThread::resetAudio(double ptsSec, double rate)
{
    const AVRational tb = m_audioFmt->streams[m_audioReadIdx]->time_base;
    const auto ts = std::llround((ptsSec + m_startPts) / av_q2d(tb));
    av_seek_frame(m_audioFmt, m_audioReadIdx, ts, AVSEEK_FLAG_BACKWARD);
    avcodec_flush_buffers(m_adec);
    swr_close(m_swr);
    swr_init(m_swr);
    m_stretch.setRate(rate);
    m_stretch.reset();
    m_audioStartPts = ptsSec;
    m_audioInputEndPts.reset();
    m_audioOutputFrame = 0;
}

void DecoderThread::runAudio()
{
    // Audio and video are intentionally separate demux/decoder pipelines.
    // Some DVR MP4s store a whole second of video before the audio packets;
    // pacing the video queue must never block the audio producer.
    bool initialized = false;
    bool eof = false;
    constexpr size_t readAheadBytes =
        TimeStretch::kSampleRate * kAudioFrameBytes * kAudioReadAheadMs / 1000;
    for (;;) {
        double target = 0.0;
        double rate = 1.0;
        bool reset = false;
        {
            QMutexLocker lk(&m_ctrlMutex);
            for (;;) {
                if (m_stop.load())
                    return;
                const bool changed = !initialized || m_audioWorkerGeneration != m_audioGeneration;
                if (!m_paused && m_audioEnabled.load() &&
                    (changed || (!eof && m_ring->readable() < readAheadBytes))) {
                    if (changed) {
                        m_audioWorkerGeneration = m_audioGeneration;
                        target = m_audioClockOrigin;
                        rate = m_rate;
                        reset = true;
                        initialized = true;
                        eof = false;
                    }
                    break;
                }
                m_ctrlCond.wait(&m_ctrlMutex, 8);
            }
        }
        if (reset)
            resetAudio(target, rate);
        if (!audioWorkCurrent())
            continue;
        if (av_read_frame(m_audioFmt, m_audioPkt) < 0) {
            decodeAudioPacket(nullptr);
            if (audioWorkCurrent())
                flushStretchedAudio();
            eof = true;
            continue;
        }
        if (m_audioPkt->stream_index == m_audioReadIdx)
            decodeAudioPacket(m_audioPkt);
        av_packet_unref(m_audioPkt);
    }
}

void DecoderThread::decodeAudioPacket(AVPacket *pkt)
{
    if (!audioWorkCurrent())
        return;
    if (avcodec_send_packet(m_adec, pkt) < 0)
        return;

    while (audioWorkCurrent() &&
           avcodec_receive_frame(m_adec, m_audioFrame) == 0) {
        queueAudioFrame();
    }
}

void DecoderThread::queueAudioFrame()
{
    const AVRational tb = m_audioFmt->streams[m_audioReadIdx]->time_base;
    const double pts = framePts(m_audioFrame, tb, m_audioInputEndPts.value_or(m_audioStartPts));
    const double end = pts + static_cast<double>(m_audioFrame->nb_samples) / m_adec->sample_rate;
    const bool discontinuity = m_audioInputEndPts &&
        std::fabs(pts - *m_audioInputEndPts) > kAudioTimestampTolerance;
    const double trimBefore = discontinuity ? std::max(m_audioStartPts, *m_audioInputEndPts)
                                            : m_audioStartPts;
    if (end <= trimBefore)
        return;

    if (discontinuity) {
        flushStretchedAudio();
        swr_close(m_swr);
        if (swr_init(m_swr) < 0)
            return;
        m_stretch.reset();
    }
    const int64_t delay = swr_get_delay(m_swr, m_adec->sample_rate);
    const int outSamples = static_cast<int>(
        av_rescale_rnd(delay + m_audioFrame->nb_samples, TimeStretch::kSampleRate,
                       m_adec->sample_rate, AV_ROUND_UP));

    m_swrBuf.resize(static_cast<size_t>(outSamples) * TimeStretch::kChannels);
    const uint8_t *const *inData = m_audioFrame->extended_data;
    uint8_t *out[] = {reinterpret_cast<uint8_t *>(m_swrBuf.data())};
    const int converted = swr_convert(m_swr, out, outSamples, inData, m_audioFrame->nb_samples);
    if (converted <= 0)
        return;

    const double convertedPts = pts - static_cast<double>(delay) / m_adec->sample_rate;
    const double trimmed = std::clamp((trimBefore - convertedPts) * TimeStretch::kSampleRate,
                                      0.0, static_cast<double>(converted));
    const int skip = qRound(trimmed);
    if (!m_audioInputEndPts || discontinuity) {
        const double firstPts = convertedPts + static_cast<double>(skip) / TimeStretch::kSampleRate;
        const double outputFrame = (firstPts - m_audioStartPts) * TimeStretch::kSampleRate / m_stretch.rate();
        m_audioOutputFrame = std::max<int64_t>(m_audioOutputFrame, std::llround(outputFrame));
    }
    m_audioInputEndPts = end;
    const int16_t *samples = m_swrBuf.data() + skip * TimeStretch::kChannels;
    const size_t frames = static_cast<size_t>(converted - skip);

    submitPcm(samples, frames);
}

void DecoderThread::submitPcm(const int16_t *samples, size_t frames)
{
    if (!frames)
        return;
    if (std::fabs(m_stretch.rate() - 1.0) < 1e-9) {
        pushAudio(samples, frames);
    } else {
        m_stretchBuf.clear();
        m_stretch.process(samples, frames, m_stretchBuf);
        pushAudio(m_stretchBuf.data(), m_stretchBuf.size() / TimeStretch::kChannels);
    }
}

void DecoderThread::flushStretchedAudio()
{
    if (!m_audioInputEndPts || !m_ring)
        return;
    if (m_swr && m_adec) {
        const auto delay = swr_get_delay(m_swr, m_adec->sample_rate);
        const int samples = static_cast<int>(av_rescale_rnd(
            delay, TimeStretch::kSampleRate, m_adec->sample_rate, AV_ROUND_UP));
        if (samples > 0) {
            m_swrBuf.resize(static_cast<size_t>(samples) * TimeStretch::kChannels);
            uint8_t *output[] = {reinterpret_cast<uint8_t *>(m_swrBuf.data())};
            const int converted = swr_convert(m_swr, output, samples, nullptr, 0);
            if (converted > 0)
                submitPcm(m_swrBuf.data(), static_cast<size_t>(converted));
        }
    }
    if (std::fabs(m_stretch.rate() - 1.0) >= 1e-9) {
        m_stretchBuf.clear();
        m_stretch.flush(m_stretchBuf);
        pushAudio(m_stretchBuf.data(), m_stretchBuf.size() / TimeStretch::kChannels);
    }
}

void DecoderThread::doSeek(double ptsSec)
{
    const int64_t ts = static_cast<int64_t>((ptsSec + m_startPts) * AV_TIME_BASE);
    av_seek_frame(m_fmt, -1, ts, AVSEEK_FLAG_BACKWARD);
    avcodec_flush_buffers(m_vdec);
    m_previewTarget = ptsSec;
    av_frame_unref(m_previewPicture);
    m_lastVideoPts = ptsSec - 1.0 / m_fps;
}

void DecoderThread::doFrameStep(double basePts, int direction, quint64 requestId)
{
    // Seek by stream timestamp, not an approximation using average fps.
    // Backward steps seek just before the current frame, even at keyframes.
    const double tick = av_q2d(m_vTimeBase);
    const int64_t ts = std::llround((basePts + m_startPts) / tick) - (direction < 0 ? 1 : 0);
    const double eps = std::max(1e-9, tick * 0.25);
    m_previewTarget.reset();
    av_frame_unref(m_previewPicture);
    m_lastVideoPts = basePts - 1.0 / m_fps;
    bool done = false;
    bool failed = av_seek_frame(m_fmt, m_videoIdx, ts, AVSEEK_FLAG_BACKWARD) < 0;
    if (failed)
        failed = av_seek_frame(m_fmt, -1, static_cast<int64_t>(
                    std::max(0.0, basePts - (direction < 0 ? 1.0 / m_fps : 0.0) + m_startPts)
                    * AV_TIME_BASE), AVSEEK_FLAG_BACKWARD) < 0;
    avcodec_flush_buffers(m_vdec);

    auto saveCandidate = [&](double pts) {
        av_frame_unref(m_previewPicture);
        if (av_frame_ref(m_previewPicture, m_frame) >= 0)
            m_previewPts = pts;
    };
    auto receive = [&] {
        while (!done && !m_stop.load() && std::isnan(m_seekTarget.load()) &&
               avcodec_receive_frame(m_vdec, m_frame) == 0) {
            const double pts = framePts(m_frame, m_vTimeBase, m_lastVideoPts + 1.0 / m_fps);
            m_lastVideoPts = pts;
            if (direction > 0) {
                saveCandidate(pts);
                if (pts > basePts + eps)
                    done = true;
            } else if (pts < basePts - eps) {
                saveCandidate(pts);
            } else {
                // At the first frame there is no previous frame; stay there.
                if (!m_previewPicture->data[0])
                    saveCandidate(pts);
                done = true;
            }
        }
    };
    while (!failed && !done && !m_stop.load() && std::isnan(m_seekTarget.load())) {
        if (av_read_frame(m_fmt, m_pkt) < 0) {
            if (avcodec_send_packet(m_vdec, nullptr) >= 0)
                receive();
            break;
        }
        if (m_pkt->stream_index == m_videoIdx) {
            if (avcodec_send_packet(m_vdec, m_pkt) >= 0)
                receive();
        }
        av_packet_unref(m_pkt);
    }
    if (m_stop.load() || !std::isnan(m_seekTarget.load())) {
        av_frame_unref(m_previewPicture);
        return;
    }
    auto chosen = takePreviewFrame();
    double pts = basePts;
    {
        QMutexLocker control(&m_ctrlMutex);
        if (m_stop.load() || !std::isnan(m_seekTarget.load()) || !m_paused)
            return;
        if (chosen) {
            pts = std::max(0.0, chosen->pts);
            m_clockPts = pts;
            m_audioClockOrigin = pts;
            QMutexLocker queue(&m_qMutex);
            m_frames.clear();
            m_frames.push_back(std::move(chosen));
            m_resumeNeedsSeek = true;
        }
    }
    emit frameStepCompleted(requestId, pts);
}

void DecoderThread::run()
{
    std::thread audio;
    if (m_audioFmt && m_ring)
        audio = std::thread([this] { runAudio(); });
    m_lastVideoPts = -1.0 / m_fps;

    while (true) {
        double seek;
        int step = 0;
        quint64 stepId = 0;
        {
            QMutexLocker lk(&m_ctrlMutex);
            while (!m_stop.load() && std::isnan(m_seekTarget.load()) &&
                   (m_ended.load() || (m_paused && !m_previewTarget))) {
                m_ctrlCond.wait(&m_ctrlMutex);
            }
            if (m_stop.load())
                break;
            seek = m_seekTarget.exchange(std::nan(""));
            step = m_pendingStep;
            stepId = m_pendingStepId;
            m_pendingStep = 0;
            m_pendingStepId = 0;
        }
        if (!std::isnan(seek)) {
            if (step)
                doFrameStep(seek, step, stepId);
            else
                doSeek(seek);
            continue;
        }

        if (av_read_frame(m_fmt, m_pkt) < 0) {
            decodeVideoPacket(nullptr);
            if (auto preview = takePreviewFrame()) {
                QMutexLocker control(&m_ctrlMutex);
                if (std::isnan(m_seekTarget.load())) {
                    QMutexLocker queue(&m_qMutex);
                    m_frames.push_back(std::move(preview));
                }
            }
            const double end = m_duration > 0.0 ? m_duration : m_lastVideoPts + 1.0 / m_fps;
            if (paceWait(end)) {
                {
                    QMutexLocker lk(&m_ctrlMutex);
                    if (!std::isnan(m_seekTarget.load()) || m_stop.load())
                        continue;
                    m_clockPts = end;
                    m_paused = true;
                    m_ended.store(true);
                }
                emit playbackEnded();
            }
            continue;
        }

        if (m_pkt->stream_index == m_videoIdx)
            decodeVideoPacket(m_pkt);
        av_packet_unref(m_pkt);
    }

    m_ctrlCond.wakeAll();
    if (audio.joinable())
        audio.join();
    closeCodecs();
}

int DecoderThread::queuedFrames()
{
    QMutexLocker lk(&m_qMutex);
    return static_cast<int>(m_frames.size());
}

double DecoderThread::lastDecodedPts()
{
    QMutexLocker lk(&m_qMutex);
    return m_frames.empty() ? -1.0 : m_frames.back()->pts;
}

bool DecoderThread::pausedState()
{
    QMutexLocker lk(&m_ctrlMutex);
    return m_paused;
}

bool DecoderThread::popFrameIfReady(double targetPts, QImage &image, double &pts)
{
    QMutexLocker lk(&m_qMutex);
    if (m_frames.empty())
        return false;

    // B 帧会使解码序 != 显示序：在所有已到达（pts <= target）的帧中
    // 取 pts 最大者显示，并丢弃全部已到达帧（过期帧不再显示）。
    int best = -1;
    for (int i = 0; i < static_cast<int>(m_frames.size()); ++i) {
        if (m_frames[i]->pts <= targetPts &&
            (best < 0 || m_frames[i]->pts > m_frames[best]->pts))
            best = i;
    }
    if (best < 0)
        return false;

    image = m_frames[best]->image;
    pts = m_frames[best]->pts;
    ++m_dbgPops;
    // 单次 remove_if + erase（注意：remove_if 之后的尾元素是被 move 过的
    // 空 shared_ptr，不可再次遍历解引用）
    const auto newEnd = std::remove_if(
        m_frames.begin(), m_frames.end(),
        [targetPts](const std::shared_ptr<DecodedFrame> &f) {
            return f->pts <= targetPts;
        });
    m_dbgErase += static_cast<int>(m_frames.end() - newEnd);
    m_frames.erase(newEnd, m_frames.end());
    return true;
}

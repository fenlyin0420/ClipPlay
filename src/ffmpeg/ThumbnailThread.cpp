#include "ThumbnailThread.h"

#include <QDeadlineTimer>
#include <algorithm>
#include <memory>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

namespace {
class ThumbnailInput
{
public:
    ThumbnailInput(const std::atomic<quint64> &revision, quint64 source)
        : m_revision(revision), m_source(source) {}

    ~ThumbnailInput()
    {
        sws_freeContext(m_scaler);
        av_frame_free(&m_previous);
        av_frame_free(&m_frame);
        av_packet_free(&m_packet);
        avcodec_free_context(&m_codec);
        avformat_close_input(&m_format);
    }

    bool open(const QString &path)
    {
        m_deadline.setRemainingTime(2000);
        m_format = avformat_alloc_context();
        if (!m_format)
            return false;
        m_format->interrupt_callback = {&interrupt, this};
        if (avformat_open_input(&m_format, path.toUtf8().constData(), nullptr, nullptr) < 0 ||
            avformat_find_stream_info(m_format, nullptr) < 0)
            return false;
        const int index = av_find_best_stream(m_format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (index < 0)
            return false;
        m_stream = m_format->streams[index];
        const AVCodec *codec = avcodec_find_decoder(m_stream->codecpar->codec_id);
        if (!codec)
            return false;
        m_codec = avcodec_alloc_context3(codec);
        if (!m_codec || avcodec_parameters_to_context(m_codec, m_stream->codecpar) < 0)
            return false;
        m_codec->pkt_timebase = m_stream->time_base;
        m_codec->thread_count = 1;
        if (avcodec_open2(m_codec, codec, nullptr) < 0)
            return false;
        m_packet = av_packet_alloc();
        m_frame = av_frame_alloc();
        m_previous = av_frame_alloc();
        return m_packet && m_frame && m_previous;
    }

    QImage frameAt(double seconds)
    {
        m_deadline.setRemainingTime(1500);
        av_frame_unref(m_previous);
        const AVRational timeBase = m_stream->time_base;
        const int64_t origin = m_format->start_time == AV_NOPTS_VALUE ? 0 : m_format->start_time;
        const int64_t target = av_rescale_q(origin + qRound64(seconds * AV_TIME_BASE),
                                            AV_TIME_BASE_Q, timeBase);
        int64_t seek = target;
        if (m_stream->start_time != AV_NOPTS_VALUE) {
            seek = std::max(seek, m_stream->start_time);
            if (m_stream->duration > 0)
                seek = std::min(seek, m_stream->start_time + m_stream->duration - 1);
        }
        if (av_seek_frame(m_format, m_stream->index, seek, AVSEEK_FLAG_BACKWARD) < 0)
            return {};
        avcodec_flush_buffers(m_codec);

        // Decode in presentation order and use the frame that covers the hover time.
        while (!interrupted()) {
            const int read = av_read_frame(m_format, m_packet);
            if (read < 0 && read != AVERROR_EOF)
                break;
            if (read >= 0 && m_packet->stream_index != m_stream->index) {
                av_packet_unref(m_packet);
                continue;
            }
            const int sent = avcodec_send_packet(m_codec, read == AVERROR_EOF ? nullptr : m_packet);
            av_packet_unref(m_packet);
            if (sent < 0)
                break;
            while (!interrupted() && avcodec_receive_frame(m_codec, m_frame) == 0) {
                const int64_t pts = m_frame->best_effort_timestamp;
                if (pts == AV_NOPTS_VALUE || pts >= target) {
                    AVFrame *picture = pts > target && m_previous->buf[0] ? m_previous : m_frame;
                    QImage result = convert(picture);
                    av_frame_unref(m_frame);
                    return result;
                }
                av_frame_unref(m_previous);
                av_frame_move_ref(m_previous, m_frame);
            }
            if (read == AVERROR_EOF)
                break;
        }
        return !interrupted() && m_previous->buf[0] ? convert(m_previous) : QImage();
    }

    bool interrupted() const
    {
        return m_revision.load() != m_source || m_deadline.hasExpired();
    }

private:
    static int interrupt(void *opaque)
    {
        return static_cast<ThumbnailInput *>(opaque)->interrupted();
    }

    QImage convert(AVFrame *frame)
    {
        const AVRational sar = av_guess_sample_aspect_ratio(m_format, m_stream,
                                                            frame);
        const double aspect = sar.num > 0 && sar.den > 0 ? av_q2d(sar) : 1.0;
        const QSizeF displaySize(frame->width * aspect, frame->height);
        const QSize size = displaySize.scaled(384, 216, Qt::KeepAspectRatio).toSize().expandedTo({1, 1});
        QImage image(size, QImage::Format_RGB888);
        if (image.isNull())
            return {};
        m_scaler = sws_getCachedContext(m_scaler, frame->width, frame->height,
                                       static_cast<AVPixelFormat>(frame->format),
                                       size.width(), size.height(), AV_PIX_FMT_RGB24,
                                       SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!m_scaler)
            return {};
        uint8_t *pixels[4] = {image.bits()};
        int stride[4] = {int(image.bytesPerLine())};
        return sws_scale(m_scaler, frame->data, frame->linesize, 0, frame->height,
                         pixels, stride) > 0 ? image : QImage();
    }

    const std::atomic<quint64> &m_revision;
    const quint64 m_source;
    QDeadlineTimer m_deadline;
    AVFormatContext *m_format = nullptr;
    AVCodecContext *m_codec = nullptr;
    AVStream *m_stream = nullptr;
    AVPacket *m_packet = nullptr;
    AVFrame *m_frame = nullptr;
    AVFrame *m_previous = nullptr;
    SwsContext *m_scaler = nullptr;
};
}

ThumbnailThread::~ThumbnailThread()
{
    {
        QMutexLocker lock(&m_mutex);
        m_stopping = true;
        ++m_sourceRevision;
        m_wake.wakeOne();
    }
    wait();
}

void ThumbnailThread::setSource(const QString &path)
{
    QMutexLocker lock(&m_mutex);
    m_path = path;
    m_pending.reset();
    ++m_sourceRevision;
    m_wake.wakeOne();
}

void ThumbnailThread::request(quint64 hover, double seconds)
{
    QMutexLocker lock(&m_mutex);
    if (m_path.isEmpty())
        return;
    m_pending = Request{hover, seconds};
    if (!isRunning())
        start();
    m_wake.wakeOne();
}

void ThumbnailThread::clearPending()
{
    QMutexLocker lock(&m_mutex);
    m_pending.reset();
}

void ThumbnailThread::run()
{
    std::unique_ptr<ThumbnailInput> input;
    quint64 source = 0;
    for (;;) {
        std::optional<Request> request;
        QString path;
        quint64 revision;
        {
            QMutexLocker lock(&m_mutex);
            while (!m_stopping && !m_pending && source == m_sourceRevision)
                m_wake.wait(&m_mutex);
            if (m_stopping)
                return;
            request = m_pending;
            m_pending.reset();
            revision = m_sourceRevision;
            path = m_path;
        }
        if (source != revision) {
            input.reset();
            source = revision;
        }
        if (!request || source != m_sourceRevision)
            continue;
        if (!input) {
            input = std::make_unique<ThumbnailInput>(m_sourceRevision, source);
            if (!input->open(path))
                input.reset();
        }
        const QImage image = input ? input->frameAt(request->seconds) : QImage();
        if (input && input->interrupted())
            input.reset();
        if (source == m_sourceRevision)
            emit ready(request->hover, request->seconds, image);
    }
}

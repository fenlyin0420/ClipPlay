#include "platform/AudioSink.h"
#include "ffmpeg/AudioRing.h"
#include "ffmpeg/DecoderThread.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QByteArray>
#include <QIODevice>
#include <QMediaDevices>
#include <QTimer>
#include <algorithm>
#include <optional>

namespace {
constexpr int kSampleRate = TimeStretch::kSampleRate;
constexpr int kFrameBytes = TimeStretch::kChannels * sizeof(int16_t);
constexpr int kTargetBytes = kSampleRate * kFrameBytes * 32 / 1000;
constexpr int64_t kResyncThresholdFrames = kSampleRate / 40;
}

struct AudioSink::Backend
{
    Backend()
    {
        timer.setTimerType(Qt::PreciseTimer);
        timer.setInterval(5);
        QObject::connect(&timer, &QTimer::timeout, [this] { pump(); });
    }

    void resetStream()
    {
        if (output)
            sink->reset();
        output = nullptr;
        nextFrame.reset();
        pending.clear();
    }

    void fail()
    {
        timer.stop();
        clock->setAudioEnabled(false);
        resetStream();
        sink.reset();
    }

    void pump()
    {
        const AudioPlayback current = clock->audioPlayback();
        if (output && (!current.playing || current.generation != generation))
            resetStream();
        if (!current.playing)
            return;

        if (!output) {
            output = sink->start();
            if (!output) {
                fail();
                return;
            }
            generation = current.generation;
        }
        if (sink->state() == QAudio::StoppedState) {
            fail();
            return;
        }

        if (pending.isEmpty()) {
            const qsizetype free = sink->bytesFree();
            const qsizetype queued = std::max<qsizetype>(0, sink->bufferSize() - free);
            const qsizetype frames = std::min<qsizetype>(free, kTargetBytes - queued) / kFrameBytes;
            if (frames <= 0)
                return;
            const auto expected = current.frame + queued / kFrameBytes;
            const auto frame = nextFrame && std::abs(*nextFrame - expected) <= kResyncThresholdFrames
                                   ? *nextFrame : expected;
            pending.resize(frames * kFrameBytes);
            ring->render(reinterpret_cast<uint8_t *>(pending.data()), pending.size(),
                         frame * kFrameBytes, generation);
            nextFrame = frame + frames;
        }

        const qint64 written = output->write(pending);
        if (written < 0)
            fail();
        else if (written > 0)
            pending.remove(0, written);
    }

    QTimer timer;
    std::unique_ptr<QAudioSink> sink;
    QIODevice *output = nullptr;
    AudioRing *ring = nullptr;
    DecoderThread *clock = nullptr;
    uint64_t generation = 0;
    std::optional<int64_t> nextFrame;
    QByteArray pending;
    double volume = 1.0;
    bool muted = false;
};

AudioSink::AudioSink() : m_backend(std::make_unique<Backend>()) {}

AudioSink::~AudioSink()
{
    close();
}

bool AudioSink::open(AudioRing &ring, DecoderThread &clock)
{
    close();
    QAudioFormat format;
    format.setSampleRate(kSampleRate);
    format.setChannelCount(TimeStretch::kChannels);
    format.setSampleFormat(QAudioFormat::Int16);
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.isNull() || !device.isFormatSupported(format))
        return false;

    m_backend->ring = &ring;
    m_backend->clock = &clock;
    m_backend->sink = std::make_unique<QAudioSink>(device, format);
    m_backend->sink->setBufferSize(kTargetBytes);
    m_backend->sink->setVolume(m_backend->muted ? 0.0 : m_backend->volume);
    m_backend->timer.start();
    return true;
}

void AudioSink::close()
{
    m_backend->timer.stop();
    m_backend->resetStream();
    m_backend->sink.reset();
    m_backend->ring = nullptr;
    m_backend->clock = nullptr;
}

bool AudioSink::isOpen() const
{
    return static_cast<bool>(m_backend->sink);
}

void AudioSink::setVolume(double volume)
{
    m_backend->volume = std::clamp(volume, 0.0, 1.0);
    if (m_backend->sink && !m_backend->muted)
        m_backend->sink->setVolume(m_backend->volume);
}

void AudioSink::setMuted(bool muted)
{
    m_backend->muted = muted;
    if (m_backend->sink)
        m_backend->sink->setVolume(muted ? 0.0 : m_backend->volume);
}

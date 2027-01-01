#include "platform/AudioSink.h"
#include "ffmpeg/AudioRing.h"
#include "ffmpeg/DecoderThread.h"

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <optional>
#include <thread>

namespace {

// 48kHz / 16bit / 立体声；Windows 音频引擎会自动转换到设备混音格式
constexpr DWORD kRate = TimeStretch::kSampleRate;
constexpr WORD  kChannels = TimeStretch::kChannels;
constexpr WORD  kBits = 16;
constexpr int kFrameBytes = kChannels * (kBits / 8);
constexpr int64_t kResyncThresholdFrames = kRate / 40;

} // namespace

struct AudioSink::Backend
{
    ~Backend() { close(); }

    bool open(AudioRing &ring, DecoderThread &clock);
    void close();
    bool initComAndDevice();
    void fillBuffer(BYTE *data, UINT32 frames, int64_t position, uint64_t generation);
    void run();

    AudioRing *m_ring = nullptr;
    DecoderThread *m_clock = nullptr;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_initOk{false};
    std::atomic<float> m_volume{1.0f};
    std::atomic<bool> m_muted{false};
    HANDLE m_initDone = nullptr;
    UINT32 m_bufferFrames = 0;
    bool m_comInitialized = false;
    std::thread m_thread;

    // 设备对象只由输出线程访问。
    IMMDevice *mdevice = nullptr;
    IAudioClient *mclient = nullptr;
    IAudioRenderClient *mrender = nullptr;
};

bool AudioSink::Backend::open(AudioRing &ring, DecoderThread &clock)
{
    if (m_running.load())
        return true;
    close();

    m_ring = &ring;
    m_clock = &clock;
    m_initOk.store(false);

    m_initDone = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m_initDone)
        return false;

    m_running.store(true);
    m_thread = std::thread([this] { run(); });

    if (WaitForSingleObject(m_initDone, 3000) == WAIT_OBJECT_0 && m_initOk.load())
        return true;
    close();
    return false;
}

void AudioSink::Backend::close()
{
    m_running.store(false);
    if (m_thread.joinable())
        m_thread.join();
    if (m_initDone) {
        CloseHandle(m_initDone);
        m_initDone = nullptr;
    }
    m_ring = nullptr;
    m_clock = nullptr;
}

bool AudioSink::Backend::initComAndDevice()
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    m_comInitialized = SUCCEEDED(hr);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE)
        return false;

    IMMDeviceEnumerator *enumerator = nullptr;
    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                          __uuidof(IMMDeviceEnumerator),
                          reinterpret_cast<void **>(&enumerator));
    if (FAILED(hr))
        return false;

    hr = enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia,
                                              reinterpret_cast<IMMDevice **>(&mdevice));
    enumerator->Release();
    if (FAILED(hr))
        return false;

    IAudioClient *client = nullptr;
    hr = mdevice->Activate(
        __uuidof(IAudioClient), CLSCTX_ALL, nullptr,
        reinterpret_cast<void **>(&client));
    if (FAILED(hr))
        return false;
    mclient = client;

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = kChannels;
    wfx.nSamplesPerSec = kRate;
    wfx.wBitsPerSample = kBits;
    wfx.nBlockAlign = kChannels * kBits / 8;
    wfx.nAvgBytesPerSec = kRate * wfx.nBlockAlign;

    REFERENCE_TIME period = 100000;
    client->GetDevicePeriod(&period, nullptr);
    const DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 3 * period, 0, &wfx, nullptr);
    if (FAILED(hr))
        return false;

    UINT32 bufferFrames = 0;
    hr = client->GetBufferSize(&bufferFrames);
    if (FAILED(hr))
        return false;
    m_bufferFrames = bufferFrames;

    IAudioRenderClient *render = nullptr;
    hr = client->GetService(__uuidof(IAudioRenderClient),
                            reinterpret_cast<void **>(&render));
    if (FAILED(hr))
        return false;
    mrender = render;

    return true;
}

void AudioSink::Backend::fillBuffer(BYTE *data, UINT32 frames, int64_t position, uint64_t generation)
{
    m_ring->render(data, static_cast<size_t>(frames) * kFrameBytes,
                   position * kFrameBytes, generation);

    const float gain = m_muted.load() ? 0.0f : m_volume.load();
    if (gain >= 0.999f)
        return;

    int16_t *samples = reinterpret_cast<int16_t *>(data);
    const size_t count = static_cast<size_t>(frames) * kChannels;
    for (size_t i = 0; i < count; ++i) {
        const float v = std::lrintf(samples[i] * gain);
        samples[i] = static_cast<int16_t>(
            std::clamp(v, -32768.0f, 32767.0f));
    }
}

void AudioSink::Backend::run()
{
    const bool ok = initComAndDevice();
    m_initOk.store(ok);
    SetEvent(m_initDone);

    if (ok) {
        IAudioClient *client = mclient;
        IAudioRenderClient *render = mrender;
        IAudioClock *deviceClock = nullptr;
        UINT64 deviceFrequency = 0;
        if (SUCCEEDED(client->GetService(__uuidof(IAudioClock),
                                         reinterpret_cast<void **>(&deviceClock))))
            deviceClock->GetFrequency(&deviceFrequency);
        bool started = false;
        uint64_t generation = 0;
        uint64_t submittedFrames = 0;
        std::optional<int64_t> nextFrame;

        while (m_running.load()) {
            const AudioPlayback clock = m_clock->audioPlayback();
            if (started && (!clock.playing || clock.generation != generation)) {
                if (FAILED(client->Stop()) || FAILED(client->Reset()))
                    break;
                started = false;
                submittedFrames = 0;
                nextFrame.reset();
            }
            if (!clock.playing) {
                Sleep(4);
                continue;
            }
            generation = clock.generation;

            UINT32 padding = 0;
            if (FAILED(client->GetCurrentPadding(&padding)))
                break; // 设备失效
            if (padding >= m_bufferFrames) {
                Sleep(4);
                continue;
            }

            const UINT32 avail = m_bufferFrames - padding;
            BYTE *buf = nullptr;
            if (FAILED(render->GetBuffer(avail, &buf)))
                break;
            // 设备时钟还能看到已离开共享缓冲、但尚未播放的样本。
            int64_t queuedFrames = padding;
            int64_t tolerance = kResyncThresholdFrames;
            UINT64 played = 0;
            if (started && deviceFrequency > 0 && SUCCEEDED(deviceClock->GetPosition(&played, nullptr))) {
                const double deviceQueue = submittedFrames - static_cast<double>(played) * kRate / deviceFrequency;
                if (deviceQueue >= 0 && deviceQueue <= 3.0 * m_bufferFrames) {
                    queuedFrames = std::max<int64_t>(padding, std::llround(deviceQueue));
                    tolerance = kRate / 80;
                }
            }
            // 小幅轮询抖动不打断连续 PCM。
            const int64_t expected = clock.frame + queuedFrames;
            const int64_t frame = nextFrame && std::abs(*nextFrame - expected) <= tolerance
                                    ? *nextFrame : expected;
            fillBuffer(buf, avail, frame, generation);
            if (FAILED(render->ReleaseBuffer(avail, 0)))
                break;
            submittedFrames += avail;
            nextFrame = frame + avail;
            if (!started) {
                if (FAILED(client->Start()))
                    break;
                started = true;
            }
        }

        if (started)
            client->Stop();
        if (deviceClock)
            deviceClock->Release();
        if (m_running.load())
            m_clock->setAudioEnabled(false);
    }

    // 清理（本线程创建，本线程释放）
    if (mrender) { mrender->Release(); mrender = nullptr; }
    if (mclient) { mclient->Release(); mclient = nullptr; }
    if (mdevice) { mdevice->Release(); mdevice = nullptr; }
    if (m_comInitialized) CoUninitialize();
    m_running.store(false);
}

AudioSink::AudioSink() : m_backend(std::make_unique<Backend>()) {}

AudioSink::~AudioSink() = default;

bool AudioSink::open(AudioRing &ring, DecoderThread &clock)
{
    return m_backend->open(ring, clock);
}

void AudioSink::close()
{
    m_backend->close();
}

bool AudioSink::isOpen() const
{
    return m_backend->m_running.load();
}

void AudioSink::setVolume(double volume)
{
    m_backend->m_volume.store(static_cast<float>(std::clamp(volume, 0.0, 1.0)));
}

void AudioSink::setMuted(bool muted)
{
    m_backend->m_muted.store(muted);
}

#include "WasapiSink.h"
#include "AudioRing.h"

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <cstring>
#include <cmath>
#include <algorithm>

namespace {

// 48kHz / 16bit / 立体声；Windows 音频引擎会自动转换到设备混音格式
constexpr DWORD kRate = 48000;
constexpr WORD  kChannels = 2;
constexpr WORD  kBits = 16;

// IAudioClient vtable 中 Start 的槽位（QI/AddRef/Release 之后第 8 个方法）。
// 顺序依据：Windows SDK Audioclient.h、MinGW、Wine IDL 三者一致，
// 且已在本机用 tools/wasapi_probe2.cpp 实测确认。
constexpr int kStartVtableSlot = 10;

} // namespace

WasapiSink::WasapiSink() = default;

WasapiSink::~WasapiSink()
{
    close();
}

bool WasapiSink::open(AudioRing *ring)
{
    if (m_running.load())
        return true;
    if (!ring)
        return false;

    m_ring = ring;
    m_initOk.store(false);

    // 事件句柄必须在启动线程前创建（否则工作线程还没创建它，
    // open() 会跳过等待并误报失败 → 音频被禁用）
    if (!m_initDone)
        m_initDone = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m_initDone)
        return false;
    ResetEvent(m_initDone);

    m_running.store(true);
    m_thread = std::thread([this] { run(); });

    WaitForSingleObject(m_initDone, 3000);
    return m_initOk.load();
}

void WasapiSink::close()
{
    if (!m_running.exchange(false)) {
        if (m_thread.joinable())
            m_thread.join();
        return;
    }
    if (m_thread.joinable())
        m_thread.join();
    m_ring = nullptr;
}

void WasapiSink::setVolume(double v)
{
    m_volume.store(static_cast<float>(std::clamp(v, 0.0, 1.0)));
}

void WasapiSink::setMuted(bool muted)
{
    m_muted.store(muted);
}

bool WasapiSink::initComAndDevice()
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    m_comInitialized = SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE;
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
    hr = static_cast<IMMDevice *>(mdevice)->Activate(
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

    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, &wfx, nullptr);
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

    // 通过 vtable 槽位调用 Start(flags=0)，绕过 MinGW 头文件的参数缺失缺陷。
    // flags=0 → 轮询模式（不需要事件句柄）。
    using StartFn = HRESULT(STDMETHODCALLTYPE *)(void *, DWORD);
    void **vtable = *reinterpret_cast<void ***>(client);
    const StartFn startFn = reinterpret_cast<StartFn>(vtable[kStartVtableSlot]);
    hr = startFn(client, 0);
    if (FAILED(hr))
        return false;

    return true;
}

void WasapiSink::fillBuffer(BYTE *data, UINT32 frames)
{
    const size_t bytesNeeded = static_cast<size_t>(frames) * kChannels * (kBits / 8);
    const size_t got = m_ring && !m_paused.load() ? m_ring->read(data, bytesNeeded) : 0;
    if (got < bytesNeeded)
        memset(data + got, 0, bytesNeeded - got); // 欠载补静音

    const float gain = m_muted.load() ? 0.0f : m_volume.load();
    if (gain >= 0.999f)
        return;

    int16_t *samples = reinterpret_cast<int16_t *>(data);
    const size_t count = bytesNeeded / 2;
    for (size_t i = 0; i < count; ++i) {
        const float v = std::lrintf(samples[i] * gain);
        samples[i] = static_cast<int16_t>(
            std::clamp(v, -32768.0f, 32767.0f));
    }
}

void WasapiSink::run()
{
    if (!m_initDone) { // open() 应已创建；双重保险
        m_initDone = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!m_initDone) {
            m_running.store(false);
            return;
        }
    }

    const bool ok = initComAndDevice();
    m_initOk.store(ok);
    SetEvent(m_initDone);

    if (ok) {
        IAudioClient *client = static_cast<IAudioClient *>(mclient);
        IAudioRenderClient *render = static_cast<IAudioRenderClient *>(mrender);

        // 轮询填充：缓冲有空间就立即填充（保持低延迟），
        // 缓冲满（引擎未消费或已填满）时短暂休眠。
        while (m_running.load()) {
            UINT32 padding = 0;
            if (FAILED(client->GetCurrentPadding(&padding)))
                break; // 设备失效
            if (padding >= m_bufferFrames) {
                Sleep(8);
                continue;
            }

            const UINT32 avail = m_bufferFrames - padding;
            BYTE *buf = nullptr;
            if (FAILED(render->GetBuffer(avail, &buf)))
                break;
            fillBuffer(buf, avail);
            if (FAILED(render->ReleaseBuffer(avail, 0)))
                break;
        }

        // Stop 同样通过 vtable 槽位调用（Start 之后一个槽位）
        using StopFn = HRESULT(STDMETHODCALLTYPE *)(void *);
        void **vtable = *reinterpret_cast<void ***>(client);
        const StopFn stopFn = reinterpret_cast<StopFn>(vtable[kStartVtableSlot + 1]);
        stopFn(client);
    }

    // 清理（本线程创建，本线程释放）
    if (mrender) { static_cast<IAudioRenderClient *>(mrender)->Release(); mrender = nullptr; }
    if (mclient) { static_cast<IAudioClient *>(mclient)->Release(); mclient = nullptr; }
    if (mdevice) { static_cast<IMMDevice *>(mdevice)->Release(); mdevice = nullptr; }
    if (menumerator) { static_cast<IMMDeviceEnumerator *>(menumerator)->Release(); menumerator = nullptr; }
    if (m_initDone) { CloseHandle(m_initDone); m_initDone = nullptr; }
    if (m_comInitialized) CoUninitialize();
    m_running.store(false);
}

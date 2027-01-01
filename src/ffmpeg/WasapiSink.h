#pragma once
#include <atomic>
#include <thread>
#include <windows.h>

class AudioRing;

// 基于 WASAPI 共享模式的 PCM 音频输出（48kHz / s16 / 立体声）。
// 内部工作线程以轮询方式从 AudioRing 取数据填充渲染缓冲。
// 系统音频引擎会自动把 48k/s16 混入设备混音格式，无需手动转换。
//
// 实现说明：MinGW 的 audioclient.h 中 IAudioClient::Start 缺少 flags 参数
//（已知头文件缺陷），且实测 SetEventHandle 在本机行为异常，因此这里采用
// 轮询模式，并通过 vtable 槽位 10 调用 Start(flags=0)。
// 槽位 10 = Start 已通过本机实测确认（tools/wasapi_probe2.cpp）：
// 调用后音频引擎持续消费渲染缓冲；槽位 11/12（Stop/Reset）则不会。
class WasapiSink
{
public:
    WasapiSink();
    ~WasapiSink();

    // 打开默认输出设备并开始播放。失败返回 false（视频仍可正常播放）。
    bool open(AudioRing *ring);
    void close();
    bool isOpen() const { return m_running.load(); }

    void setVolume(double v);          // 0.0 ~ 1.0
    void setMuted(bool muted);
    void setPaused(bool paused) { m_paused.store(paused); }
    bool isMuted() const { return m_muted.load(); }

private:
    bool initComAndDevice();           // 仅工作线程调用
    void fillBuffer(BYTE *data, UINT32 frames);
    void run();                        // 工作线程主体

    AudioRing *m_ring = nullptr;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_initOk{false};
    std::atomic<float> m_volume{1.0f};
    std::atomic<bool> m_muted{false};
    std::atomic<bool> m_paused{false};

    HANDLE m_initDone = nullptr;     // 初始化完成通知（manual-reset）
    UINT32 m_bufferFrames = 0;      // 共享缓冲最大帧数
    bool m_comInitialized = false;
    std::thread m_thread;

    // COM / WASAPI 对象（仅在工作线程访问）
    void *menumerator = nullptr;    // IMMDeviceEnumerator*
    void *mdevice = nullptr;        // IMMDevice*
    void *mclient = nullptr;        // IAudioClient*
    void *mrender = nullptr;        // IAudioRenderClient*
};

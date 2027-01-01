// 功能级探测：用指定 vtable 槽位作为 Start，跑完整事件驱动流程。
// 哪个槽位能触发缓冲事件，哪个就是真正的 IAudioClient::Start。
// 编译：g++ wasapi_probe.cpp -o wasapi_probe.exe -lole32 -lmmdevapi -DSTART_SLOT=10
#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <cstdio>
#include <cmath>
#include <cstdint>

#ifndef START_SLOT
#define START_SLOT 10
#endif

typedef HRESULT(__fastcall *SlotFn)(void *, DWORD);

int main()
{
    printf("=== probing IAudioClient::Start at vtable slot %d ===\n", START_SLOT);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    IMMDeviceEnumerator *en = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), (void **)&en))) {
        printf("no enumerator\n"); return 1;
    }
    IMMDevice *dev = nullptr;
    if (FAILED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev))) {
        printf("no default render device\n"); return 1;
    }
    IAudioClient *cl = nullptr;
    if (FAILED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void **)&cl))) {
        printf("activate failed\n"); return 1;
    }

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = 48000;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 4;
    wfx.nAvgBytesPerSec = 192000;

    HRESULT hr = cl->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, &wfx, nullptr);
    printf("Initialize: 0x%08X\n", (unsigned)hr);
    if (FAILED(hr)) return 1;

    void **vt = *reinterpret_cast<void ***>(cl);
    SlotFn slotCall = reinterpret_cast<SlotFn>(vt[START_SLOT]);

    // SetEventHandle（两种候选顺序下都在槽位 13）
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    typedef HRESULT(__fastcall *SetEventFn)(void *, HANDLE);
    HRESULT hr2 = reinterpret_cast<SetEventFn>(vt[13])(cl, ev);
    printf("SetEventHandle(slot 13): 0x%08X\n", (unsigned)hr2);

    // Start（带 EVENTCALLBACK 标志）
    HRESULT hr3 = slotCall(cl, 0x4);
    printf("Start(slot %d, flags=0x4): 0x%08X\n", START_SLOT, (unsigned)hr3);
    if (FAILED(hr3)) {
        printf("=> NOT start (failed)\n");
        cl->Release(); dev->Release(); en->Release();
        return 1;
    }

    // 跑 2 秒，统计事件触发与缓冲填充
    IAudioRenderClient *rc = nullptr;
    hr = cl->GetService(__uuidof(IAudioRenderClient), (void **)&rc);
    printf("GetService render: 0x%08X\n", (unsigned)hr);

    UINT32 bufFrames = 0;
    cl->GetBufferSize(&bufFrames);

    int events = 0, fills = 0;
    double phase = 0.0;
    const DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 2000) {
        DWORD wr = WaitForSingleObject(ev, 500);
        if (wr != WAIT_OBJECT_0) continue;
        ++events;
        UINT32 padding = 0;
        cl->GetCurrentPadding(&padding);
        if (padding >= bufFrames) continue;
        const UINT32 avail = bufFrames - padding;
        BYTE *buf = nullptr;
        if (FAILED(rc->GetBuffer(avail, &buf))) continue;
        int16_t *s = reinterpret_cast<int16_t *>(buf);
        for (UINT32 i = 0; i < avail * 2; ++i) {
            s[i] = static_cast<int16_t>(12000.0 * sin(phase));
            phase += 2.0 * 3.14159265358979 * 440.0 / 48000.0;
        }
        rc->ReleaseBuffer(avail, 0);
        ++fills;
    }

    printf("events fired: %d, buffers filled: %d (bufferFrames=%u)\n",
           events, fills, bufFrames);
    printf("=> slot %d %s\n", START_SLOT,
           (events > 0 && fills > 0) ? "IS the real Start (event-driven works)"
                                     : "is NOT the real Start");

    // 清理：Stop 在 Start 之后一个槽位（两种候选顺序均成立）
    SlotFn stopCall = reinterpret_cast<SlotFn>(vt[START_SLOT + 1]);
    HRESULT hr4 = stopCall(cl, 0);
    printf("Stop(slot %d): 0x%08X\n", START_SLOT + 1, (unsigned)hr4);

    rc->Release();
    cl->Release();
    dev->Release();
    en->Release();
    CoUninitialize();
    return (events > 0 && fills > 0) ? 0 : 2;
}

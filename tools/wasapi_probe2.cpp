// 功能检测：轮询模式下调用候选槽位作为 Start，
// 观察音频引擎是否真正消费渲染缓冲（fills 计数）。
// 编译：g++ wasapi_probe2.cpp -o p.exe -lole32 -lmmdevapi -DSTART_SLOT=10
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
    printf("=== functional probe: Start candidate = slot %d ===\n", START_SLOT);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    IMMDeviceEnumerator *en = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), (void **)&en)))
        return 1;
    IMMDevice *dev = nullptr;
    if (FAILED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev)))
        return 1;
    IAudioClient *cl = nullptr;
    if (FAILED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void **)&cl)))
        return 1;

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = 48000;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 4;
    wfx.nAvgBytesPerSec = 192000;

    if (FAILED(cl->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, &wfx, nullptr))) {
        printf("Initialize failed\n");
        return 1;
    }

    IAudioRenderClient *rc = nullptr;
    if (FAILED(cl->GetService(__uuidof(IAudioRenderClient), (void **)&rc))) {
        printf("GetService failed\n");
        return 1;
    }

    UINT32 bufFrames = 0;
    cl->GetBufferSize(&bufFrames);

    void **vt = *reinterpret_cast<void ***>(cl);
    SlotFn cand = reinterpret_cast<SlotFn>(vt[START_SLOT]);
    HRESULT hr = cand(cl, 0); // flags=0 → 轮询模式
    printf("candidate slot %d (flags=0): 0x%08X, bufferFrames=%u\n",
           START_SLOT, (unsigned)hr, bufFrames);

    // 400ms 轮询填充：若引擎在消费，padding 会循环，fills 持续增长
    int fills = 0;
    double phase = 0;
    const DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 400) {
        UINT32 padding = 0;
        cl->GetCurrentPadding(&padding);
        if (padding < bufFrames) {
            const UINT32 avail = bufFrames - padding;
            BYTE *buf = nullptr;
            if (SUCCEEDED(rc->GetBuffer(avail, &buf))) {
                int16_t *s = reinterpret_cast<int16_t *>(buf);
                for (UINT32 i = 0; i < avail * 2; ++i) {
                    s[i] = static_cast<int16_t>(10000.0 * sin(phase));
                    phase += 2.0 * 3.14159265358979 * 440.0 / 48000.0;
                }
                rc->ReleaseBuffer(avail, 0);
                ++fills;
            }
        }
        Sleep(5);
    }

    printf("fills in 400ms: %d\n", fills);
    printf("=> slot %d %s\n", START_SLOT,
           fills >= 5 ? "IS Start (engine consuming)" : "is NOT Start");

    rc->Release();
    cl->Release();
    dev->Release();
    en->Release();
    CoUninitialize();
    return fills >= 5 ? 0 : 2;
}

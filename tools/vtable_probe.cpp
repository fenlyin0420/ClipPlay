// 探测本机 IAudioClient vtable 中 Start/Stop/Reset 的真实槽位顺序
#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <cstdio>

int main()
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    printf("CoInitialize: 0x%08X\n", (unsigned)hr);

    IMMDeviceEnumerator *en = nullptr;
    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                          __uuidof(IMMDeviceEnumerator), (void **)&en);
    printf("Enumerator: 0x%08X\n", (unsigned)hr);
    if (FAILED(hr)) return 1;

    IMMDevice *dev = nullptr;
    hr = en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev);
    printf("Device: 0x%08X\n", (unsigned)hr);
    if (FAILED(hr)) return 1;

    IAudioClient *cl = nullptr;
    hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void **)&cl);
    printf("Activate: 0x%08X\n", (unsigned)hr);
    if (FAILED(hr)) return 1;

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = 48000;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 4;
    wfx.nAvgBytesPerSec = 192000;

    hr = cl->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, &wfx, nullptr);
    printf("Initialize: 0x%08X\n", (unsigned)hr);
    if (FAILED(hr)) return 1;

    // 判别 Start 槽位：带 EVENTCALLBACK(0x4) 标志但不调用 SetEventHandle：
    //   若是 Start → 返回 AUDCLNT_E_EVENTHANDLE_NOT_SET = 0x88780014
    //   若是 Reset/Stop → 标志被忽略，返回 S_OK 或其它错误
    typedef HRESULT(__fastcall *SlotFn)(void *, DWORD);
    void **vt = *reinterpret_cast<void ***>(cl);
    for (int i = 10; i <= 12; ++i) {
        SlotFn fn = reinterpret_cast<SlotFn>(vt[i]);
        HRESULT r = fn(cl, 0x4);
        printf("vtable slot %2d (flags=0x4): 0x%08X\n", i, (unsigned)r);
    }

    // 再验证：设好事件句柄后，对判定的 Start 槽位用 0x4 应成功。
    // （此处仅额外打印槽位 10/11/12 用 flags=0 的结果供对照）
    for (int i = 10; i <= 12; ++i) {
        SlotFn fn = reinterpret_cast<SlotFn>(vt[i]);
        HRESULT r = fn(cl, 0);
        printf("vtable slot %2d (flags=0):   0x%08X\n", i, (unsigned)r);
    }

    cl->Release();
    dev->Release();
    en->Release();
    CoUninitialize();
    return 0;
}

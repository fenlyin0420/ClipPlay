// TimeStretch 独立验证：
//  1) rate=1.0 时输出长度应与输入一致（归一化 OLA 无损重建）
//  2) rate=2.0 时输出长度应约为输入的一半，且频率（音调）不变
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include "../src/ffmpeg/TimeStretch.h"

int main()
{
    const int rate = TimeStretch::kSampleRate;
    const int frames = rate; // 1 秒
    std::vector<int16_t> in(static_cast<size_t>(frames) * TimeStretch::kChannels);
    for (int i = 0; i < frames; ++i) {
        const int16_t v = static_cast<int16_t>(12000.0 * std::sin(2.0 * M_PI * 440.0 * i / rate));
        in[i * 2] = v;
        in[i * 2 + 1] = v;
    }

    // 测试 1：rate = 1.0
    {
        TimeStretch ts;
        ts.setRate(1.0);
        std::vector<int16_t> out;
        out.reserve(in.size());
        ts.process(in.data(), frames, out);
        ts.flush(out); // 排空尾部滞留样本
        const double ratio = static_cast<double>(out.size() / 2) / frames;
        printf("rate=1.0: out frames=%zu (expect %d), ratio=%.4f %s\n",
               out.size() / 2, frames, ratio,
               (std::fabs(ratio - 1.0) < 0.05) ? "PASS" : "FAIL");
    }

    // 测试 2：rate = 2.0
    {
        TimeStretch ts;
        ts.setRate(2.0);
        std::vector<int16_t> out;
        out.reserve(in.size());
        ts.process(in.data(), frames, out);
        ts.flush(out);
        const double ratio = static_cast<double>(out.size() / 2) / frames;
        // 频率检测：过零点间隔
        int zc = 0;
        double prev = out.empty() ? 0 : out[0];
        for (size_t i = 1; i < out.size() / 2; ++i) {
            const double cur = out[i * 2];
            if (prev <= 0 && cur > 0) ++zc;
            prev = cur;
        }
        const double outSec = ratio;
        const double freq = zc / std::max(outSec, 1e-9);
        printf("rate=2.0: out frames=%zu, ratio=%.4f (expect ~0.5), freq=%.1f Hz (expect ~440) %s\n",
               out.size() / 2, ratio, freq,
               (std::fabs(ratio - 0.5) < 0.08 && std::fabs(freq - 440.0) < 40.0) ? "PASS" : "FAIL");
    }

    // 测试 3：rate = 0.5（减速）
    {
        TimeStretch ts;
        ts.setRate(0.5);
        std::vector<int16_t> out;
        ts.process(in.data(), frames, out);
        ts.flush(out);
        const double ratio = static_cast<double>(out.size() / 2) / frames;
        printf("rate=0.5: ratio=%.4f (expect ~2.0) %s\n",
               ratio, (std::fabs(ratio - 2.0) < 0.15) ? "PASS" : "FAIL");
    }

    // 测试 4：极端倍速 16.0 / 0.1 不崩溃且有输出
    {
        for (double r : {16.0, 0.1}) {
            TimeStretch ts;
            ts.setRate(r);
            std::vector<int16_t> out;
            // 分块喂入，模拟真实流
            for (int off = 0; off < frames; off += 1024) {
                const int n = std::min(1024, frames - off);
                ts.process(in.data() + off * 2, n, out);
            }
            printf("rate=%5.1f: out frames=%zu %s\n", r, out.size() / 2,
                   out.empty() ? "FAIL(empty)" : "PASS(non-empty)");
        }
    }
    return 0;
}

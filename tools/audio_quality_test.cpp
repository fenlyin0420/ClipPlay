#include "ffmpeg/TimeStretch.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
constexpr double pi = 3.14159265358979323846;
std::vector<int16_t> makeTone(int frames, double hz)
{
    std::vector<int16_t> pcm(static_cast<size_t>(frames) * 2);
    for (int i = 0; i < frames; ++i) {
        const auto s = static_cast<int16_t>(12000 * std::sin(2 * pi * hz * i / 48000));
        pcm[2*i] = s;
        pcm[2*i+1] = -s; // anti-phase stereo exposes accidental downmix
    }
    return pcm;
}
std::vector<int16_t> stretch(const std::vector<int16_t> &in, double r, size_t chunk)
{
    TimeStretch t;
    t.setRate(r);
    std::vector<int16_t> output;
    for (size_t i = 0; i < in.size()/2; i += chunk)
        t.process(in.data()+i*2, std::min(chunk,in.size()/2-i),output);
    t.flush(output);
    const auto before = output.size();
    t.flush(output);
    if (before != output.size())
        return {};
    return output;
}
}

int main()
{
    bool ok = true;
    constexpr int frames = 96000;
    const double targetRms = 12000/std::sqrt(2.0);
    int count = 0;
    for (double hz : {173.0,440.0,997.0}) {
        const auto in = makeTone(frames,hz);
        for (double r : {0.1,0.5,0.8,1.0,1.2,2.0,4.0,16.0}) {
            const auto out = stretch(in,r,1024);
            const auto n = out.size()/2;
            bool pass = n == static_cast<size_t>(std::llround(frames/r));
            if (r == 1.0) pass &= out == in;
            double minRms = 1e9, maxRms = 0;
            size_t windows = 0;
            constexpr size_t win = 960;
            for (size_t i=win; i+2*win<n; i+=win) {
                double energy=0;
                for (size_t j=i;j<i+win;++j) {
                    energy += double(out[j*2])*out[j*2];
                    pass &= out[j*2] == -out[j*2+1];
                }
                const double rms=std::sqrt(energy/win);
                minRms=std::min(minRms,rms);
                maxRms=std::max(maxRms,rms);
                ++windows;
            }
            pass &= windows > 0 && minRms > .85*targetRms && maxRms < 1.15*targetRms;
            size_t crossing=0;
            for(size_t i=win+1;i+win<n;++i)
                if(out[(i-1)*2]<=0&&out[i*2]>0) ++crossing;
            const double freq=double(crossing)*48000/(n-2*win);
            // Short accelerated clips have one-cycle counting quantization.
            pass &= std::abs(freq-hz) < std::max(0.06*hz,48000.0/(n-2*win)*1.5);
            printf("%.0fHz %.1fx frames=%zu RMS %.0f..%.0f pitch %.1fHz %s\n",
                   hz,r,n,minRms,maxRms,freq,pass?"PASS":"FAIL");
            ok &= pass; ++count;
        }
    }
    const auto shortTone=makeTone(12000,440);
    for(double r:{0.1,0.8,16.0})
        ok &= stretch(shortTone,r,137)==stretch(shortTone,r,2048);
    for(double r:{0.1,1.0,16.0}) {
        const auto tiny=makeTone(75,440);
        ok &= stretch(tiny,r,7).size()/2==static_cast<size_t>(std::llround(75/r));
    }
    printf("%d tone/rate combinations, chunk independence, short input and stereo: %s\n",count,ok?"PASS":"FAIL");
    return ok?0:1;
}

#pragma once
#include <cstddef>
#include <cstdint>
#include <array>
#include <vector>

// Streaming waveform-similarity overlap-add (WSOLA) for 48 kHz stereo PCM.
// Fixed output hop, rate-scaled input position, shared stereo correlation.
// The nominal input position is absolute, so alignment never accumulates drift.
class TimeStretch
{
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kChannels = 2;
    static constexpr int kSynthesisHop = 480; // 10 ms
    static constexpr int kWindow = 2 * kSynthesisHop;
    static constexpr int kSearch = 480;       // +/- 10 ms

    TimeStretch();
    void setRate(double rate);
    double rate() const { return m_rate; }
    double inputWindowSeconds() const;
    void reset();
    void process(const int16_t *in, size_t frames, std::vector<int16_t> &out);
    void flush(std::vector<int16_t> &out);

private:
    void produce(bool finishing, std::vector<int16_t> &out);
    void discardOldInput();
    size_t chooseWindow(size_t nominal, size_t first, size_t last) const;
    double similarity(size_t start) const;
    int16_t sample(size_t frame, int channel) const;

    double m_rate = 1.0;
    std::vector<int16_t> m_input;
    std::array<int16_t, kSynthesisHop * kChannels> m_tail{};
    size_t m_inputBase = 0;
    size_t m_totalInput = 0;
    size_t m_emitted = 0;
    bool m_flushed = false;
};

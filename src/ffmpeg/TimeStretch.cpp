#include "TimeStretch.h"
#include <cmath>
#include <algorithm>
#include <array>

namespace {
constexpr float kEps = 1e-6f;

inline int16_t clamp16(float v)
{
    if (v > 32767.0f)  return 32767;
    if (v < -32768.0f) return -32768;
    return static_cast<int16_t>(lrintf(v));
}
} // namespace

TimeStretch::TimeStretch()
{
    configure();
}

void TimeStretch::setRate(double rate)
{
    if (!(rate > 0.0))
        rate = 0.01;
    rate = std::min(rate, 64.0);
    if (std::fabs(rate - m_rate) < 1e-9)
        return;
    m_rate = rate;
    reset();
}

void TimeStretch::reset()
{
    configure();
}

void TimeStretch::configure()
{
    const int maxHop = std::max(1, static_cast<int>(std::ceil(m_A / m_rate)));
    m_N = 2 * std::max(m_A, maxHop);
    m_M = m_N + maxHop;

    m_win.assign(m_N, 0.0f);
    for (int k = 0; k < m_N; ++k)
        m_win[k] = static_cast<float>(0.5 * (1.0 - std::cos(2.0 * M_PI * k / m_N)));

    m_acc.assign(static_cast<size_t>(m_M) * kChannels, 0.0f);
    m_norm.assign(m_M, 0.0f);
    m_in.assign(static_cast<size_t>(m_N) * kChannels, 0.0f);
    m_inHead = m_analyzed = m_outConfirmed = m_outPlaced = 0;
}

void TimeStretch::process(const int16_t *in, size_t frames,
                          std::vector<int16_t> &out)
{
    const size_t window = static_cast<size_t>(m_N);
    while (frames > 0) {
        const size_t count = std::min(frames, window - (m_inHead - m_analyzed));
        for (size_t i = 0; i < count; ++i) {
            const size_t slot = (m_inHead + i) % window;
            m_in[slot * 2] = in[i * 2];
            m_in[slot * 2 + 1] = in[i * 2 + 1];
        }
        m_inHead += count;
        in += count * kChannels;
        frames -= count;
        if (m_inHead - m_analyzed == window)
            placeWindow(out);
    }
}

void TimeStretch::placeWindow(std::vector<int16_t> &out)
{
    for (int k = 0; k < m_N; ++k) {
        const size_t is = (m_analyzed + k) % static_cast<size_t>(m_N);
        const size_t os = (m_outPlaced + k) % static_cast<size_t>(m_M);
        const float w2 = m_win[k] * m_win[k];
        m_acc[os * 2] += m_in[is * 2] * w2;
        m_acc[os * 2 + 1] += m_in[is * 2 + 1] * w2;
        m_norm[os] += w2;
    }
    m_analyzed += static_cast<size_t>(m_A);
    // 按总样本数舍入，避免每个窗口的舍入误差累加成音画漂移。
    m_outPlaced = static_cast<size_t>(std::llround(m_analyzed / m_rate));
    while (m_outConfirmed < m_outPlaced) {
        const size_t os = m_outConfirmed % static_cast<size_t>(m_M);
        const float n = m_norm[os];
        if (n > kEps) {
            out.push_back(clamp16(m_acc[os * 2] / n));
            out.push_back(clamp16(m_acc[os * 2 + 1] / n));
        } else {
            out.push_back(0);
            out.push_back(0);
        }
        m_acc[os * 2] = 0.0f;
        m_acc[os * 2 + 1] = 0.0f;
        m_norm[os] = 0.0f;
        ++m_outConfirmed;
    }
}

void TimeStretch::flush(std::vector<int16_t> &out)
{
    const size_t target = static_cast<size_t>(std::llround(m_inHead / m_rate));
    if (m_outConfirmed >= target)
        return;
    const std::array<int16_t, kAnalysisHop * kChannels> silence{};
    while (m_outConfirmed < target)
        process(silence.data(), kAnalysisHop, out);
    out.resize(out.size() - (m_outConfirmed - target) * kChannels);
}

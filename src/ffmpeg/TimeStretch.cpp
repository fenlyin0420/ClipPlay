#include "TimeStretch.h"
#include <cmath>
#include <algorithm>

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
    m_S = std::max(1, static_cast<int>(std::lround(m_A / m_rate)));
    m_N = 2 * std::max(m_A, m_S);
    m_M = m_N + m_S + 64;

    m_win.assign(m_N, 0.0f);
    for (int k = 0; k < m_N; ++k)
        m_win[k] = static_cast<float>(0.5 * (1.0 - std::cos(2.0 * M_PI * k / m_N)));

    m_acc.assign(static_cast<size_t>(m_M) * kChannels, 0.0f);
    m_norm.assign(m_M, 0.0f);
    m_in.assign(static_cast<size_t>(m_N + m_A) * kChannels, 0.0f);
    m_inHead = m_analyzed = m_outConfirmed = m_outPlaced = 0;
}

void TimeStretch::process(const int16_t *in, size_t frames,
                          std::vector<int16_t> &out)
{
    const size_t inCap = static_cast<size_t>(m_N + m_A);

    // 1) 输入写入环形缓冲
    for (size_t i = 0; i < frames; ++i) {
        const size_t slot = (m_inHead + i) % inCap;
        m_in[slot * 2 + 0] = static_cast<float>(in[i * 2 + 0]);
        m_in[slot * 2 + 1] = static_cast<float>(in[i * 2 + 1]);
    }
    m_inHead += frames;

    // 2) 对每个可得的 N 样本分析帧做加窗并放置到合成位置
    while (m_inHead - m_analyzed >= static_cast<size_t>(m_N)) {
        const size_t q = m_outPlaced; // 本帧合成起点
        for (int k = 0; k < m_N; ++k) {
            const size_t is = (m_analyzed + k) % inCap;
            const float w = m_win[k];
            const float w2 = w * w;
            const size_t os = (q + k) % static_cast<size_t>(m_M);
            m_acc[os * 2 + 0] += m_in[is * 2 + 0] * w2;
            m_acc[os * 2 + 1] += m_in[is * 2 + 1] * w2;
            m_norm[os] += w2;
        }
        m_outPlaced += static_cast<size_t>(m_S);
        m_analyzed += static_cast<size_t>(m_A);

        // 3) 输出已确认区域（所有可能覆盖它的帧都已放置）
        while (m_outConfirmed + static_cast<size_t>(m_S) <= m_outPlaced) {
            const size_t x = m_outConfirmed;
            const size_t os = x % static_cast<size_t>(m_M);
            const float n = m_norm[os];
            if (n > kEps) {
                out.push_back(clamp16(m_acc[os * 2 + 0] / n));
                out.push_back(clamp16(m_acc[os * 2 + 1] / n));
            } else {
                out.push_back(0);
                out.push_back(0);
            }
            m_acc[os * 2 + 0] = 0.0f;
            m_acc[os * 2 + 1] = 0.0f;
            m_norm[os] = 0.0f;
            ++m_outConfirmed;
        }
    }
}

void TimeStretch::flush(std::vector<int16_t> &out)
{
    // 输入已结束：把已确定区域的滞留样本全部输出。
    // 最后放置的帧覆盖到 placed - S + N - 1，其后不可能再有数据。
    const size_t end = m_outPlaced + static_cast<size_t>(m_N)
                     - static_cast<size_t>(m_S);
    while (m_outConfirmed <= end) {
        const size_t x = m_outConfirmed;
        const size_t os = x % static_cast<size_t>(m_M);
        const float n = m_norm[os];
        if (n > kEps) {
            out.push_back(clamp16(m_acc[os * 2 + 0] / n));
            out.push_back(clamp16(m_acc[os * 2 + 1] / n));
        } else {
            out.push_back(0);
            out.push_back(0);
        }
        m_acc[os * 2 + 0] = 0.0f;
        m_acc[os * 2 + 1] = 0.0f;
        m_norm[os] = 0.0f;
        ++m_outConfirmed;
    }
}

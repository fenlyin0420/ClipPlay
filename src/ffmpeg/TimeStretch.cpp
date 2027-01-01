#include "TimeStretch.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kEps = 1e-9;
}

TimeStretch::TimeStretch() = default;

void TimeStretch::setRate(double rate)
{
    if (!std::isfinite(rate) || rate <= 0.0)
        rate = 1.0;
    rate = std::clamp(rate, 0.1, 16.0);
    if (std::abs(rate - m_rate) < kEps)
        return;
    m_rate = rate;
    reset();
}

double TimeStretch::inputWindowSeconds() const
{
    // Upper bound of the source data needed for the next full output block.
    return (kWindow + kSearch + kSynthesisHop * m_rate) / kSampleRate;
}

void TimeStretch::reset()
{
    m_input.clear();
    m_tail.fill(0);
    m_inputBase = m_totalInput = m_emitted = 0;
    m_flushed = false;
}

void TimeStretch::process(const int16_t *in, size_t frames, std::vector<int16_t> &out)
{
    if (!frames || m_flushed)
        return;
    m_totalInput += frames;
    if (std::abs(m_rate - 1.0) < kEps) {
        out.insert(out.end(), in, in + frames * kChannels);
        m_emitted += frames;
        return;
    }
    m_input.insert(m_input.end(), in, in + frames * kChannels);
    produce(false, out);
    discardOldInput();
}

int16_t TimeStretch::sample(size_t frame, int channel) const
{
    // At EOF extend the last real sample rather than introducing a long
    // artificial zero-padded window. Streaming windows are fully in range.
    if (m_totalInput == 0 || m_input.empty())
        return 0;
    frame = std::clamp(frame, m_inputBase, m_totalInput - 1);
    return m_input[(frame - m_inputBase) * kChannels + channel];
}

double TimeStretch::similarity(size_t start) const
{
    double cross = 0.0, energyA = 0.0, energyB = 0.0;
    for (int i = 0; i < kSynthesisHop; ++i) {
        for (int c = 0; c < kChannels; ++c) {
            const double a = m_tail[i * kChannels + c];
            const double b = sample(start + i, c);
            cross += a * b;
            energyA += a * a;
            energyB += b * b;
        }
    }
    if (energyA < 1.0 || energyB < 1.0)
        return 0.0;
    return cross / std::sqrt(energyA * energyB);
}

size_t TimeStretch::chooseWindow(size_t nominal, size_t first, size_t last) const
{
    const size_t center = std::clamp(nominal, first, last);
    size_t best = center;
    auto score = [&](size_t i) {
        const double distance = std::abs(static_cast<double>(i) - nominal);
        return similarity(i) - 0.015 * distance / kSearch;
    };
    double bestScore = score(center);
    auto consider = [&](size_t i) {
        const double s = score(i);
        if (s > bestScore) {
            bestScore = s;
            best = i;
        }
    };

    // A coarse scan followed by a sample-accurate local refinement keeps
    // the per-second cost bounded even at very low rates.
    constexpr size_t stride = 4;
    for (size_t i = first; i <= last; i += stride)
        consider(i);
    consider(last);
    const size_t low = best > stride ? std::max(first, best - stride) : first;
    const size_t high = std::min(last, best + stride);
    for (size_t i = low; i <= high; ++i)
        consider(i);
    return best;
}

void TimeStretch::produce(bool finishing, std::vector<int16_t> &out)
{
    const size_t target = static_cast<size_t>(std::llround(m_totalInput / m_rate));
    while (m_emitted < target && m_totalInput > 0) {
        const size_t count = std::min<size_t>(kSynthesisHop, target - m_emitted);
        if (!finishing && count < kSynthesisHop)
            break;

        const size_t nominal = static_cast<size_t>(std::llround(m_emitted * m_rate));
        size_t start = 0;
        if (!m_emitted) {
            if (!finishing && m_totalInput < kWindow)
                break;
        } else {
            if (!finishing && nominal + kSearch + kWindow > m_totalInput)
                break;
            // At EOF choose the final complete window if possible.
            const size_t latest = m_totalInput > kWindow ? m_totalInput - kWindow : 0;
            const size_t center = std::min(nominal, latest);
            const size_t last = std::max(m_inputBase, std::min(center + kSearch, latest));
            const size_t earliest = center > kSearch ? center - kSearch : 0;
            const size_t first = std::max(m_inputBase, std::min(earliest, last));
            start = chooseWindow(center, first, last);
        }

        for (size_t i = 0; i < count; ++i) {
            const double w = m_emitted == 0 ? 1.0 :
                0.5 - 0.5 * std::cos(kPi * (i + 0.5) / kSynthesisHop);
            for (int c = 0; c < kChannels; ++c) {
                const double a = m_tail[i * kChannels + c];
                const double b = sample(start + i, c);
                out.push_back(static_cast<int16_t>(std::clamp(
                    std::lround(a * (1.0 - w) + b * w), -32768L, 32767L)));
            }
        }
        for (int i = 0; i < kSynthesisHop; ++i)
            for (int c = 0; c < kChannels; ++c)
                m_tail[i * kChannels + c] = sample(start + kSynthesisHop + i, c);
        m_emitted += count;
    }
}

void TimeStretch::discardOldInput()
{
    const size_t nominal = static_cast<size_t>(std::llround(m_emitted * m_rate));
    const size_t earliest = nominal > kSearch ? nominal - kSearch : 0;
    const size_t lastFullWindow = m_totalInput > kWindow ? m_totalInput - kWindow : 0;
    const size_t finalSearchStart = lastFullWindow > kSearch ? lastFullWindow - kSearch : 0;
    const size_t keep = std::max(m_inputBase, std::min(earliest, finalSearchStart));
    // Retain a complete final search region for a later EOF flush.
    if (keep - m_inputBase >= 4096) {
        m_input.erase(m_input.begin(), m_input.begin() + (keep - m_inputBase) * kChannels);
        m_inputBase = keep;
    }
}

void TimeStretch::flush(std::vector<int16_t> &out)
{
    if (m_flushed)
        return;
    produce(true, out);
    m_flushed = true;
}

#include "AudioRing.h"
#include <algorithm>
#include <cstring>

AudioRing::AudioRing(size_t capacityBytes) : m_buf(capacityBytes)
{
}

size_t AudioRing::push(const uint8_t *data, size_t bytes, int64_t offset)
{
    const std::lock_guard lock(m_mutex);
    const size_t added = std::min(bytes, m_buf.size() - m_count);
    if (added == 0)
        return 0;

    const size_t first = std::min(added, m_buf.size() - m_write);
    std::memcpy(m_buf.data() + m_write, data, first);
    std::memcpy(m_buf.data(), data + first, added - first);
    m_write = (m_write + added) % m_buf.size();
    m_count += added;
    if (!m_spans.empty() && m_spans.back().offset + static_cast<int64_t>(m_spans.back().bytes) == offset)
        m_spans.back().bytes += added;
    else
        m_spans.push_back({offset, added});
    return added;
}

void AudioRing::consume(size_t bytes)
{
    auto &span = m_spans.front();
    span.offset += static_cast<int64_t>(bytes);
    span.bytes -= bytes;
    m_read = (m_read + bytes) % m_buf.size();
    m_count -= bytes;
    if (span.bytes == 0)
        m_spans.pop_front();
}

size_t AudioRing::render(uint8_t *out, size_t bytes, int64_t offset, uint64_t generation)
{
    std::memset(out, 0, bytes);
    const std::lock_guard lock(m_mutex);
    if (generation != m_generation)
        return 0;
    size_t rendered = 0;

    const int64_t end = offset + static_cast<int64_t>(bytes);
    while (!m_spans.empty() && m_spans.front().offset < end) {
        const auto span = m_spans.front();
        if (span.offset < offset) {
            consume(std::min(span.bytes, static_cast<size_t>(offset - span.offset)));
            continue;
        }

        const size_t count = std::min(span.bytes, static_cast<size_t>(end - span.offset));
        const size_t first = std::min(count, m_buf.size() - m_read);
        auto *dest = out + (span.offset - offset);
        std::memcpy(dest, m_buf.data() + m_read, first);
        std::memcpy(dest + first, m_buf.data(), count - first);
        consume(count);
        rendered += count;
    }
    return rendered;
}

size_t AudioRing::readable() const
{
    const std::lock_guard lock(m_mutex);
    return m_count;
}

void AudioRing::reset(uint64_t generation)
{
    const std::lock_guard lock(m_mutex);
    m_generation = generation;
    m_spans.clear();
    m_read = m_write = m_count = 0;
}

#include "AudioRing.h"
#include <algorithm>

AudioRing::AudioRing(size_t capacityBytes)
{
    setCapacity(capacityBytes);
}

AudioRing::~AudioRing() = default;

void AudioRing::setCapacity(size_t bytes)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    if (bytes == m_buf.size())
        return;
    m_buf.assign(bytes, 0);
    m_r = m_w = m_count = 0;
}

size_t AudioRing::capacity() const
{
    std::lock_guard<std::mutex> lk(m_mutex);
    return m_buf.size();
}

size_t AudioRing::push(const uint8_t *data, size_t bytes)
{
    if (bytes & 1)
        --bytes; // s16 需要偶数字节
    std::lock_guard<std::mutex> lk(m_mutex);
    const size_t freeSpace = m_buf.size() - m_count;
    const size_t n = std::min(bytes, freeSpace);
    if (n == 0)
        return 0;

    size_t first = std::min(n, m_buf.size() - m_w);
    memcpy(m_buf.data() + m_w, data, first);
    if (n > first)
        memcpy(m_buf.data(), data + first, n - first);
    m_w = (m_w + n) % m_buf.size();
    m_count += n;
    m_cv.notify_all();
    return n;
}

size_t AudioRing::read(uint8_t *out, size_t maxBytes)
{
    if (maxBytes & 1)
        --maxBytes;
    std::lock_guard<std::mutex> lk(m_mutex);
    const size_t n = std::min(maxBytes, m_count);
    if (n == 0)
        return 0;

    size_t first = std::min(n, m_buf.size() - m_r);
    memcpy(out, m_buf.data() + m_r, first);
    if (n > first)
        memcpy(out + first, m_buf.data(), n - first);
    m_r = (m_r + n) % m_buf.size();
    m_count -= n;
    return n;
}

size_t AudioRing::readable() const
{
    std::lock_guard<std::mutex> lk(m_mutex);
    return m_count;
}

size_t AudioRing::writable() const
{
    std::lock_guard<std::mutex> lk(m_mutex);
    return m_buf.size() - m_count;
}

void AudioRing::clear()
{
    std::lock_guard<std::mutex> lk(m_mutex);
    m_r = m_w = m_count = 0;
}

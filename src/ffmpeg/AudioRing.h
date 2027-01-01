#pragma once
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>

// 有界 PCM 缓冲。每段数据带有相对于本次播放或跳转起点的字节位置。
class AudioRing
{
public:
    explicit AudioRing(size_t capacityBytes);

    size_t push(const uint8_t *data, size_t bytes, int64_t offset);
    // 没有对应时间的数据时输出静音，同时丢弃已经错过播放时间的数据。
    size_t render(uint8_t *out, size_t bytes, int64_t offset, uint64_t generation);
    size_t readable() const;
    void reset(uint64_t generation);

private:
    struct Span
    {
        int64_t offset;
        size_t bytes;
    };

    void consume(size_t bytes);

    mutable std::mutex m_mutex;
    std::vector<uint8_t> m_buf;
    std::deque<Span> m_spans;
    size_t m_read = 0;
    size_t m_write = 0;
    size_t m_count = 0;
    uint64_t m_generation = 0;
};

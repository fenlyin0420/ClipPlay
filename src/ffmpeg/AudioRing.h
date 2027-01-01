#pragma once
#include <cstdint>
#include <vector>
#include <mutex>
#include <condition_variable>

// 线程安全的 PCM 环形缓冲区（字节流，s16 交错）。
// 生产者：解码线程 push；消费者：WASAPI 输出线程 read。
class AudioRing
{
public:
    explicit AudioRing(size_t capacityBytes = 48000 * 2 * 2 * 2); // 默认约 2 秒
    ~AudioRing();

    void setCapacity(size_t bytes);
    size_t capacity() const;

    // 非阻塞写入：最多写入 free 空间，返回实际写入字节数（偶数对齐）。
    size_t push(const uint8_t *data, size_t bytes);
    // 非阻塞读取：返回实际读出的字节数。
    size_t read(uint8_t *out, size_t maxBytes);

    size_t readable() const;
    size_t writable() const;

    void clear();

private:
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    std::vector<uint8_t> m_buf;
    size_t m_r = 0;
    size_t m_w = 0;
    size_t m_count = 0;
};

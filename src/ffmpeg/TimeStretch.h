#pragma once
#include <cstdint>
#include <vector>

// WSOL（波形相似重叠添加）时域变速不变调算法。
// 输入/输出：48kHz s16 立体声交错。
//   rate > 1  输出变短（音频加速，音调不变）
//   rate < 1  输出变长（音频减速，音调不变）
// 实现要点：
//   - 分析 hop A=1024 固定；合成位置由累计输入位置除以倍速得到；
//   - 窗长 N = 2*max(A, S)（Hann），保证合成放置连续无空隙；
//   - 归一化重叠添加：acc += x*w^2, norm += w^2, out = acc/norm，
//     常量信号在任何倍速下精确重建，适合 0.1x ~ 16x 播放倍速。
class TimeStretch
{
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kChannels   = 2;
    static constexpr int kAnalysisHop = 1024; // A

    TimeStretch();

    void setRate(double rate); // 播放倍速（>0），改变时内部重置
    double rate() const { return m_rate; }
    double inputWindowSeconds() const { return static_cast<double>(m_N) / kSampleRate; }
    void reset();

    // 处理输入（s16 交错，frames = 每通道样本数），
    // 拉伸后的样本（s16 交错）追加到 out。
    void process(const int16_t *in, size_t frames, std::vector<int16_t> &out);

    // 输入流结束后调用：输出仍滞留的尾部样本（归一化不足处补零）。
    void flush(std::vector<int16_t> &out);

private:
    void configure(); // 依据 m_rate 计算 S/N/M 并重建缓冲
    void placeWindow(std::vector<int16_t> &out);

    double m_rate = 1.0;
    int m_A = kAnalysisHop;
    int m_N = 2048;          // 窗长
    int m_M = 0;             // 累积器长度（输出帧）

    std::vector<float> m_win;          // Hann 窗，长度 N
    std::vector<float> m_acc;          // 输出累积（交错），长度 M*2
    std::vector<float> m_norm;         // 归一化累积，长度 M
    std::vector<float> m_in;           // 输入环形缓冲（交错），长度 (N+A)*2
    size_t m_inHead = 0;               // 下一个输入样本的全局帧索引
    size_t m_analyzed = 0;             // 下一个分析帧起点（全局帧索引）
    size_t m_outConfirmed = 0;         // 待输出的第一个全局输出帧索引
    size_t m_outPlaced = 0;            // 下一个合成放置位置（全局输出帧索引）
};

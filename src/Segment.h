#pragma once
#include <QString>

// 剪辑片段（时间轴上的入点/出点，单位：秒）
struct Segment
{
    double start = 0.0;
    double end = 0.0;
    QString name; // 可选备注名

    double duration() const { return end - start; }
    bool valid() const { return end > start && start >= 0.0; }
};

// 秒 → "HH:MM:SS.mmm"
QString formatTime(double seconds);

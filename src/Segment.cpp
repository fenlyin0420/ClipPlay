#include "Segment.h"
#include <cmath>

QString formatTime(double seconds)
{
    if (seconds < 0 || !std::isfinite(seconds))
        seconds = 0;
    const qint64 totalMs = static_cast<qint64>(std::llround(seconds * 1000.0));
    const qint64 ms = totalMs % 1000;
    const qint64 totalSec = totalMs / 1000;
    const qint64 s = totalSec % 60;
    const qint64 totalMin = totalSec / 60;
    const qint64 m = totalMin % 60;
    const qint64 h = totalMin / 60;
    if (h > 0)
        return QString("%1:%2:%3.%4")
            .arg(h, 2, 10, QChar('0'))
            .arg(m, 2, 10, QChar('0'))
            .arg(s, 2, 10, QChar('0'))
            .arg(ms, 3, 10, QChar('0'));
    return QString("%1:%2.%3")
        .arg(m, 2, 10, QChar('0'))
        .arg(s, 2, 10, QChar('0'))
        .arg(ms, 3, 10, QChar('0'));
}

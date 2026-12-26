#pragma once
#include "config.h"

// 按时间先后访问固定容量的环形缓冲。满时覆盖最早的一个样本。
class ChartData {
public:
    void reset();
    void append(float value);
    int count() const { return count_; }
    float at(int index) const;  // 越界返回 NAN
    float last() const { return at(count_ - 1); }

private:
    float data_[MAX_POINTS];
    int head_ = 0;
    int count_ = 0;
};

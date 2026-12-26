#include "chart_data.h"
#include <math.h>

void ChartData::reset() {
    head_ = 0;
    count_ = 0;
}

void ChartData::append(float value) {
    if (count_ < MAX_POINTS) {
        data_[count_++] = value;
        return;
    }
    data_[head_] = value;
    if (++head_ == MAX_POINTS) head_ = 0;
}

float ChartData::at(int index) const {
    if (index < 0 || index >= count_) return NAN;
    const int pos = head_ + index;
    return data_[pos < MAX_POINTS ? pos : pos - MAX_POINTS];
}

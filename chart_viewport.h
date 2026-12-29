#pragma once
#include "chart_data.h"

struct ChartScale {
    int minimum;
    int maximum;
    float pixels_per_hpa;
    float peak;  // 窗口内的最大采样值，独立于纵轴为包含零点而扩展的范围

    int yForValue(float value) const;
};

// 只持有逻辑窗口，不复制样本。采样时跟随最新值，暂停时总点数固定。
class ChartViewport {
public:
    void followLatest(int total);
    bool seek(int start);
    bool panFrom(int initial_start, int dx);
    bool zoomAt(int requested_span, int anchor_index, int midpoint_x);

    int total() const { return total_; }
    int start() const { return start_; }
    int span() const { return span_; }
    int xForSlot(int slot, int width = CHART_W) const;  // 窗口内偏移 → 屏幕坐标
    int indexAtX(int x) const;          // 屏幕坐标 → 缓冲区逻辑索引，空窗口返回 -1
    ChartScale scale(const ChartData& data, int headroom = 0) const;

private:
    int total_ = 0;
    int start_ = 0;
    int span_ = 0;
};

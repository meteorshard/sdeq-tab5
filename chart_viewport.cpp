#include "chart_viewport.h"
#include <algorithm>
#include <math.h>

namespace {

// 绘制、选点、平移和缩放共用同一种就近舍入规则。窗口包含左右两个端点。
int slotsForPixels(int pixels, int span) {
    if (span <= 1) return 0;
    const int offset = (abs(pixels) * (span - 1) + CHART_W / 2) / CHART_W;
    return pixels < 0 ? -offset : offset;
}

int slotForX(int x, int span) {
    return slotsForPixels(std::clamp(x - CHART_X, 0, CHART_W), span);
}

} // namespace

void ChartViewport::followLatest(int total) {
    total_ = total;
    span_ = std::min(total_, CHART_VISIBLE_POINTS);
    start_ = total_ - span_;
}

bool ChartViewport::seek(int start) {
    const int next = std::clamp(start, 0, total_ - span_);
    if (start_ == next) return false;
    start_ = next;
    return true;
}

bool ChartViewport::panFrom(int initial_start, int dx) {
    return seek(initial_start - slotsForPixels(dx, span_));
}

bool ChartViewport::zoomAt(int requested_span, int anchor_index, int midpoint_x) {
    if (anchor_index < 0 || anchor_index >= total_) return false;
    const int span = std::min(total_, std::clamp(requested_span, CHART_MIN_VISIBLE_POINTS,
                                                 CHART_MAX_VISIBLE_POINTS));
    const int start = std::clamp(anchor_index - slotForX(midpoint_x, span), 0, total_ - span);
    if (span_ == span && start_ == start) return false;
    span_ = span;
    start_ = start;
    return true;
}

int ChartViewport::xForSlot(int slot, int width) const {
    if (span_ <= 1) return CHART_X + width;
    slot = std::clamp(slot, 0, span_ - 1);
    return CHART_X + (slot * width + (span_ - 1) / 2) / (span_ - 1);
}

int ChartViewport::indexAtX(int x) const {
    return span_ ? start_ + slotForX(x, span_) : -1;
}

ChartScale ChartViewport::scale(const ChartData& data, int headroom) const {
    // 零点始终在坐标范围内，最小纵向跨度为 100 hPa。
    float low = 0.0f;
    float peak = span_ ? data.at(start_) : 0.0f;
    for (int i = 0; i < span_; ++i) {
        const float sample = data.at(start_ + i);
        low = std::min(low, sample);
        peak = std::max(peak, sample);
    }
    const int minimum = (int)floorf(low);
    // 实时图在峰值上方留出动画空间，网格和每个样本始终使用同一比例。
    const int usable = CHART_H - std::clamp(headroom, 0, CHART_H - 1);
    const float range = std::max(100.f, peak - minimum);
    const int maximum = std::max(0, minimum + (int)ceilf(range * CHART_H / usable));
    return {minimum, maximum, (float)CHART_H / (maximum - minimum), peak};
}

int ChartScale::yForValue(float value) const {
    const int offset = (int)((value - minimum) * pixels_per_hpa + 0.5f);
    return CHART_Y - std::clamp(offset, 0, CHART_H);
}

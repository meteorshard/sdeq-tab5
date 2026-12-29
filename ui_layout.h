#pragma once
#include <algorithm>
#include "chart_viewport.h"
#include "measurement.h"

// 逻辑横屏坐标。触控和绘制共用命中区域，右、下边界不包含在内。
namespace Ui {

struct Rect {
    int x, y, w, h;
    constexpr bool contains(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

enum class Button { None, Primary, Latest };
inline constexpr Rect Primary{SCREEN_W - 244, 18, 220, 84};
inline constexpr Rect Latest{Primary.x, 634, Primary.w, 72};
inline constexpr Rect Plot{CHART_X, CHART_Y - CHART_H, CHART_W + 1, CHART_H + 1};
inline constexpr Rect History{456, 620, 532, 100};

inline bool hasPrimary(AppState state) {
    return state == STATE_IDLE || state == STATE_RUNNING || state == STATE_PAUSED ||
           state == STATE_CALIBRATION_FAILED || state == STATE_SENSOR_RECOVERED;
}

inline bool canJump(const ChartViewport& view) {
    return view.start() + view.span() != view.total() ||
           view.span() != std::min(view.total(), CHART_VISIBLE_POINTS);
}

inline Rect historyThumb(const ChartViewport& view) {
    const int total = view.total();
    const int range = total - view.span();
    const int w = range == 0 ? History.w :
        std::clamp((view.span() * History.w + total / 2) / total, 24, History.w - 1);
    const int x = range == 0 ? 0 : (view.start() * (History.w - w) + range / 2) / range;
    return {History.x + x, History.y + History.h / 2 - 9, w, 18};
}

} // namespace Ui

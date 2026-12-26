#include "gesture.h"
#include <algorithm>
#include <math.h>

namespace {

struct Point {
    int x;
    int y;
};

// Display 为物理竖屏 r=0，Canvas 以 r=1 绘制横屏。
Point screenPoint(const m5::touch_detail_t& touch) {
    return {std::clamp((int)touch.y, 0, SCREEN_W - 1),
            std::clamp(SCREEN_H - 1 - touch.x, 0, SCREEN_H - 1)};
}

bool insideResume(Point p) {
    return p.x >= RESUME_BTN_X && p.x < RESUME_BTN_X + RESUME_BTN_W &&
           p.y >= RESUME_BTN_Y && p.y < RESUME_BTN_Y + RESUME_BTN_H;
}

} // namespace

void PausedGesture::reset() {
    *this = PausedGesture{};
}

uint32_t PausedGesture::frameInterval() const {
    if (mode_ == Mode::Pinching || mode_ == Mode::PinchGrace) return PINCH_FRAME_MS;
    if (mode_ == Mode::Panning || mode_ == Mode::Selecting) return DRAG_FRAME_MS;
    return 0;  // 抬指后可立即提交最后一次变化，静止时没有重绘请求。
}

PausedGesture::Action PausedGesture::pinch(const m5::touch_detail_t& first,
                                           const m5::touch_detail_t& second,
                                           ChartViewport& view) {
    const bool clear_selection = selected_ >= 0;
    selected_ = -1;
    on_resume_ = false;
    const Action unchanged = clear_selection ? Action::Redraw : Action::None;

    // 触点顺序交换时保留原来的手势起点。
    const uint32_t ids = (1u << first.id) | (1u << second.id);
    if ((mode_ != Mode::Pinching && mode_ != Mode::PinchGrace) || ids != pinch_ids_) {
        pinch_ids_ = ids;
        initial_distance_ = 0.0f;
    }
    mode_ = Mode::Pinching;
    if (view.span() < 2) return unchanged;

    const Point a = screenPoint(first);
    const Point b = screenPoint(second);
    const int mid = (a.x + b.x) / 2;
    if (mid < CHART_X || mid > CHART_X + CHART_W) return unchanged;

    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    float distance = sqrtf(dx * dx + dy * dy);
    if (distance < PINCH_DISTANCE_DEADZONE_PX) return unchanged;
    if (initial_distance_ == 0.0f) {
        initial_distance_ = distance;
        initial_span_ = view.span();
        anchor_ = view.indexAtX(mid);
        return unchanged;
    }

    // 绝对比例只舍入一次，避免缓慢移动时逐帧累计取整误差。
    if (fabsf(distance - initial_distance_) < PINCH_DISTANCE_DEADZONE_PX) {
        distance = initial_distance_;
    }
    const int span = (int)(initial_span_ * initial_distance_ / distance + 0.5f);
    return view.zoomAt(span, anchor_, mid) ? Action::Redraw : unchanged;
}

PausedGesture::Action PausedGesture::update(const m5::Touch_Class& touch, uint32_t now,
                                            ChartViewport& view) {
    const auto& first = touch.getDetail();
    if (mode_ == Mode::WaitRelease) {
        if (!first.isPressed()) reset();
        return Action::None;
    }

    if (touch.getCount() >= 2 && first.isPressed()) {
        const auto& second = touch.getDetail(1);
        // M5Unified 抬指帧中两个槽位可能指向同一根手指。
        if (second.isPressed() && first.id != second.id) return pinch(first, second, view);
    }

    const Point p = screenPoint(first);
    if (!first.isPressed()) {
        const bool resume = on_resume_ && insideResume(p);
        const bool clear_selection = selected_ >= 0;
        if (active()) reset();
        if (resume) return Action::Resume;
        return clear_selection ? Action::Redraw : Action::None;
    }

    if (mode_ == Mode::Pinching) {
        lost_ms_ = now;
        mode_ = Mode::PinchGrace;
    }
    if (mode_ == Mode::PinchGrace) {
        if (now - lost_ms_ >= PINCH_TOUCH_LOST_GRACE_MS) mode_ = Mode::WaitRelease;
        return Action::None;
    }

    if (first.wasPressed()) {
        const bool clear_selection = selected_ >= 0;
        selected_ = -1;
        down_x_ = p.x;
        down_y_ = p.y;
        down_ms_ = now;
        drag_start_ = view.start();
        on_resume_ = insideResume(p);
        mode_ = Mode::Pending;
        return clear_selection ? Action::Redraw : Action::None;
    }
    if (mode_ == Mode::Idle || on_resume_) return Action::None;

    if (mode_ == Mode::Pending) {
        if (abs(p.x - down_x_) > LONG_PRESS_MOVE_PX || abs(p.y - down_y_) > LONG_PRESS_MOVE_PX) {
            mode_ = Mode::Panning;
        } else if (now - down_ms_ >= LONG_PRESS_MS) {
            mode_ = Mode::Selecting;
        } else {
            return Action::None;
        }
    }

    if (mode_ == Mode::Selecting) {
        const int index = view.indexAtX(p.x);
        if (selected_ == index) return Action::None;
        selected_ = index;
        return Action::Redraw;
    }
    return view.panFrom(drag_start_, p.x - down_x_) ? Action::Redraw : Action::None;
}

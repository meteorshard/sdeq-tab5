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

Ui::Button buttonAt(Point p, AppState state, const ChartViewport& view) {
    if (Ui::Primary.contains(p.x, p.y) && Ui::hasPrimary(state)) return Ui::Button::Primary;
    if (state == STATE_PAUSED && Ui::Latest.contains(p.x, p.y) && Ui::canJump(view)) {
        return Ui::Button::Latest;
    }
    return Ui::Button::None;
}

} // namespace

void Gesture::reset() {
    *this = Gesture{};
}

Gesture::Action Gesture::cancel() {
    const bool redraw = pressed_ != Ui::Button::None || selected_ >= 0;
    reset();
    mode_ = Mode::WaitRelease;
    return redraw ? Action::Redraw : Action::None;
}

uint32_t Gesture::frameInterval() const {
    if (mode_ == Mode::Pinching || mode_ == Mode::PinchGrace) return PINCH_FRAME_MS;
    if (mode_ == Mode::Panning || mode_ == Mode::Selecting || mode_ == Mode::History) return DRAG_FRAME_MS;
    return 0;  // 抬指后可立即提交最后一次变化，静止时没有重绘请求。
}

Gesture::Action Gesture::scrub(int x, ChartViewport& view) {
    const int travel = Ui::History.w - Ui::historyThumb(view).w;
    if (travel <= 0) return Action::None;
    // 用滑块可移动的距离反推窗口起点。按住原位时保留精确索引，消除像素舍入造成的跳动。
    const int left = std::clamp(x - Ui::History.x - thumb_grab_, 0, travel);
    const int start = x == down_x_ ? drag_start_ :
        (left * (view.total() - view.span()) + travel / 2) / travel;
    return view.seek(start) ? Action::Redraw : Action::None;
}

Gesture::Action Gesture::pinch(const m5::touch_detail_t& first,
                               const m5::touch_detail_t& second, ChartViewport& view) {
    const bool clear_selection = selected_ >= 0;
    selected_ = -1;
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

Gesture::Action Gesture::update(const m5::Touch_Class& touch, uint32_t now, ChartViewport& view,
                                AppState state) {
    const auto& first = touch.getDetail();
    if (mode_ == Mode::WaitRelease) {
        if (!first.isPressed()) reset();
        return Action::None;
    }

    const Point p = screenPoint(first);
    if (!first.isPressed()) {
        if (!active()) return Action::None;
        const Ui::Button button = pressed_;
        const bool activate = button != Ui::Button::None && first.wasReleased() &&
                              first.id == finger_id_ && buttonAt(p, state, view) == button;
        const bool redraw = button != Ui::Button::None || selected_ >= 0;
        reset();
        if (activate && button == Ui::Button::Primary) return Action::Primary;
        if (activate && button == Ui::Button::Latest) view.followLatest(view.total());
        return redraw ? Action::Redraw : Action::None;
    }

    // M5Unified 抬指帧中多个槽位可能指向同一根手指，只统计仍按下的不同触点。
    const m5::touch_detail_t* second = nullptr;
    for (int i = 1; i < touch.getCount(); ++i) {
        const auto& next = touch.getDetail(i);
        if (!next.isPressed() || next.id == first.id) continue;
        if (second && second->id != next.id) return cancel();
        second = &next;
    }
    if (second) {
        if (state != STATE_PAUSED || mode_ == Mode::Button || mode_ == Mode::History) return cancel();
        if (mode_ != Mode::Pinching && mode_ != Mode::PinchGrace) {
            const Point q = screenPoint(*second);
            if (!Ui::Plot.contains(p.x, p.y) || !Ui::Plot.contains(q.x, q.y)) return cancel();
            if (mode_ == Mode::Idle && !(first.wasPressed() && second->wasPressed())) return cancel();
        }
        return pinch(first, *second, view);
    }

    if (mode_ == Mode::Pinching) {
        lost_ms_ = now;
        mode_ = Mode::PinchGrace;
    }
    if (mode_ == Mode::PinchGrace) {
        if (now - lost_ms_ >= PINCH_TOUCH_LOST_GRACE_MS) mode_ = Mode::WaitRelease;
        return Action::None;
    }

    if (mode_ == Mode::Idle) {
        if (!first.wasPressed()) return Action::None;
        finger_id_ = first.id;
        pressed_ = buttonAt(p, state, view);
        if (pressed_ != Ui::Button::None) {
            mode_ = Mode::Button;
            return Action::Redraw;
        }
        if (state != STATE_PAUSED || view.span() == 0) return Action::None;
        down_x_ = p.x;
        down_y_ = p.y;
        down_ms_ = now;
        drag_start_ = view.start();
        if (Ui::History.contains(p.x, p.y) && view.span() < view.total()) {
            mode_ = Mode::History;
            const auto thumb = Ui::historyThumb(view);
            if (p.x >= thumb.x && p.x < thumb.x + thumb.w) {
                thumb_grab_ = p.x - thumb.x;
                return Action::None;
            }
            // 点轨道空白处将窗口中心对准手指，之后可以接着滑动。
            down_x_ = -1;
            thumb_grab_ = thumb.w / 2;
            return scrub(p.x, view);
        }
        if (!Ui::Plot.contains(p.x, p.y)) return Action::None;
        mode_ = Mode::Pending;
        return Action::None;
    }
    if (first.id != finger_id_) return cancel();
    if (mode_ == Mode::Button) {
        return buttonAt(p, state, view) == pressed_ ? Action::None : cancel();
    }
    if (mode_ == Mode::History) return scrub(p.x, view);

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

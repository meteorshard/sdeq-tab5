#pragma once
#include <M5Unified.h>
#include "ui_layout.h"

class Gesture {
public:
    enum class Action { None, Redraw, Primary };

    void reset();
    Action update(const m5::Touch_Class& touch, uint32_t now, ChartViewport& view, AppState state);
    Ui::Button pressed() const { return pressed_; }
    int selectedIndex() const { return selected_; }
    uint32_t frameInterval() const;
    bool active() const { return mode_ != Mode::Idle; }

private:
    enum class Mode { Idle, Button, History, Pending, Panning, Selecting, Pinching, PinchGrace, WaitRelease };
    Action cancel();
    Action scrub(int x, ChartViewport& view);
    Action pinch(const m5::touch_detail_t& first, const m5::touch_detail_t& second, ChartViewport& view);

    Mode mode_ = Mode::Idle;
    Ui::Button pressed_ = Ui::Button::None;
    int selected_ = -1;
    int finger_id_ = -1;
    int down_x_ = 0;
    int down_y_ = 0;
    int drag_start_ = 0;
    uint32_t down_ms_ = 0;
    int thumb_grab_ = 0;

    uint32_t pinch_ids_ = 0;
    uint32_t lost_ms_ = 0;
    float initial_distance_ = 0.0f;
    int initial_span_ = 0;
    int anchor_ = -1;
};

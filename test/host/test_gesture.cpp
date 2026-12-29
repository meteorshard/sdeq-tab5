#include <cassert>
#include "gesture.h"

namespace {
using Action = Gesture::Action;
using Point = m5gfx::touch_point_t;

Point finger(int id, int x, int y = 330) {
    return {(int16_t)(SCREEN_H - 1 - y), (int16_t)x, 10, (uint16_t)id};
}

struct Replay {
    m5gfx::LGFX_Device display;
    m5::Touch_Class touch{};
    Gesture gesture;
    ChartViewport view;
    AppState state = STATE_PAUSED;
    uint32_t now = 100;

    Replay(int span = 200, int total = 2000) {
        touch.begin(&display);
        view.followLatest(total);
        view.zoomAt(span, 300, CHART_X);
    }

    Action frame(std::initializer_list<Point> points, int dt = 10) {
        // 两次硬件上报之间 M5.update 仍会运行，清除上一帧的按下/抬起标记。
        if (dt > 1) touch.update(now + 1);
        now += dt;
        display.points = points;
        touch.update(now);
        return gesture.update(touch, now, view, state);
    }
};

void checkRelease(int remaining) {
    Replay r;
    r.frame({finger(0, 500), finger(1, 800)});
    r.frame({finger(0, 450), finger(1, 850)});
    assert(r.view.span() == 150 && r.gesture.frameInterval() == PINCH_FRAME_MS);
    const int start = r.view.start();
    r.frame({finger(remaining, remaining ? 850 : 450)});
    if (remaining == 1) {
        assert(r.touch.getCount() == 2);
        assert(r.touch.getDetail(0).id == r.touch.getDetail(1).id);
    }
    for (int i = 0; i < 10; ++i) r.frame({finger(remaining, 900 - i * 10)});
    r.frame({});
    assert(r.view.span() == 150 && r.view.start() == start && !r.gesture.active());
    r.frame({finger(0, 450)});
    assert(r.gesture.active());
}

void checkPinch(int step) {
    Replay r(50);
    r.frame({finger(0, 200), finger(1, 1100)});
    const int anchor = r.view.indexAtX(650);
    for (int d = 900 - step; d > 720; d -= step) r.frame({finger(0, 200), finger(1, 200 + d)});
    r.frame({finger(0, 200), finger(1, 920)});
    assert(r.view.span() == 63 && r.view.indexAtX(560) == anchor);
    r.frame({finger(1, 1100), finger(0, 200)});
    assert(r.view.span() == 50 && r.view.start() == 300);
}

void checkLimits() {
    Replay r;
    r.frame({finger(0, 100), finger(1, 1260)});
    r.frame({finger(0, 660), finger(1, 700)});
    assert(r.view.span() == CHART_MAX_VISIBLE_POINTS && r.view.start() == 0);
    r.frame({finger(0, 100), finger(1, 1260)});
    assert(r.view.span() == 200 && r.view.start() == 300);
    r.frame({});
    r.frame({finger(0, 660), finger(1, 700)});
    r.frame({finger(0, 100), finger(1, 1260)});
    assert(r.view.span() == CHART_MIN_VISIBLE_POINTS);
    r.frame({finger(0, 100)});
    r.frame({finger(0, 660), finger(1, 700)});
    assert(r.view.span() == 200 && r.view.start() == 300);
}

void checkHoldAndDrag() {
    for (int n : {1, 23, 40, 200, 600, 800, 1000, 1161}) {
        Replay r(n, n < 40 ? n : MAX_POINTS);
        const int slot = n > 5 ? 4 : 0;
        const int x = r.view.xForSlot(slot);
        r.frame({finger(0, x)});
        r.frame({finger(0, x)}, LONG_PRESS_MS - 1);
        assert(r.gesture.selectedIndex() == -1);
        assert(r.frame({finger(0, x)}, 1) == Action::Redraw);
        assert(r.gesture.selectedIndex() == r.view.start() + slot);
        assert(r.gesture.frameInterval() == DRAG_FRAME_MS);
        r.frame({finger(0, 1275)});
        assert(r.gesture.selectedIndex() == r.view.start() + n - 1);
        r.frame({finger(0, 10)});
        assert(r.gesture.selectedIndex() == r.view.start());
        assert(r.frame({}) == Action::Redraw && r.gesture.selectedIndex() == -1);
    }
    Replay empty(200, 0);
    empty.frame({finger(0, 50)});
    empty.frame({finger(0, 50)}, LONG_PRESS_MS + 1);
    assert(empty.gesture.selectedIndex() == -1);

    Replay r;
    r.frame({finger(0, 500)});
    assert(r.frame({finger(0, 840)}) == Action::Redraw);
    assert(r.view.start() < 300 && r.gesture.frameInterval() == DRAG_FRAME_MS);
    assert(r.frame({finger(0, 840)}) == Action::None);
    r.frame({});
    r.frame({finger(0, 1100, 32), finger(1, 700)});
    r.frame({finger(0, 1100, 32)});
    assert(r.frame({}) == Action::None);
    r.frame({finger(0, 1100, 32)});
    assert(r.frame({}) == Action::Primary);
}

void checkButtons() {
    const Point primary = finger(0, Ui::Primary.x + 12, Ui::Primary.y + 12);
    const Point latest = finger(0, Ui::Latest.x + 12, Ui::Latest.y + 12);
    for (AppState state : {STATE_IDLE, STATE_RUNNING, STATE_PAUSED, STATE_CALIBRATION_FAILED,
                           STATE_SENSOR_RECOVERED}) {
        Replay r;
        r.state = state;
        assert(r.frame({primary}) == Action::Redraw);
        assert(r.gesture.pressed() == Ui::Button::Primary);
        assert(r.frame({primary}) == Action::None);
        assert(r.frame({}) == Action::Primary && !r.gesture.active());
        assert(r.frame({}) == Action::None);

        r.frame({primary});
        assert(r.frame({finger(0, Ui::Primary.x - 1, Ui::Primary.y + 12)}) == Action::Redraw);
        assert(r.gesture.pressed() == Ui::Button::None);
        r.frame({primary});
        assert(r.frame({}) == Action::None);

        r.frame({primary});
        assert(r.frame({primary, finger(1, 500)}) == Action::Redraw);
        r.frame({primary});
        assert(r.frame({}) == Action::None);
        assert(r.frame({finger(0, 500)}) == Action::None);
        assert(r.frame({}) == Action::None);
        if (state != STATE_PAUSED) {
            assert(r.frame({latest}) == Action::None);
            assert(r.frame({}) == Action::None && r.view.start() == 300);
        }
    }
    for (AppState state : {STATE_CALIBRATING, STATE_PAUSING, STATE_SENSOR_OFFLINE}) {
        Replay r;
        r.state = state;
        assert(r.frame({primary}) == Action::None);
        assert(r.gesture.pressed() == Ui::Button::None);
        assert(r.frame({}) == Action::None);
    }

    Replay r(60);
    assert(r.frame({latest}) == Action::Redraw && r.gesture.pressed() == Ui::Button::Latest);
    assert(r.view.span() == 60 && r.view.start() == 300);
    assert(r.frame({}) == Action::Redraw);
    assert(r.view.span() == CHART_VISIBLE_POINTS && r.view.start() == 2000 - CHART_VISIBLE_POINTS);
    assert(!Ui::canJump(r.view) && r.frame({latest}) == Action::None);
    assert(r.frame({}) == Action::None);
    r.view.zoomAt(40, 1999, CHART_X + CHART_W);
    assert(r.frame({latest}) == Action::Redraw);
    assert(r.frame({primary}) == Action::Redraw);
    assert(r.frame({}) == Action::None && r.view.span() == 40);
    // 状态转换时清除按钮捕获，抬起时不能触发新状态的操作。
    r.frame({primary});
    r.gesture.reset();
    r.state = STATE_SENSOR_RECOVERED;
    assert(r.frame({primary}) == Action::None && r.frame({}) == Action::None);
}

void checkHistory() {
    const int left = Ui::History.x;
    const int right = left + Ui::History.w - 1;
    const int y = Ui::History.y + 2;  // 整个轨道高度都能拖动
    for (int span : {40, 200, CHART_MAX_VISIBLE_POINTS}) {
        Replay r(span, MAX_POINTS);
        const auto thumb = Ui::historyThumb(r.view);
        const int grab = thumb.x + thumb.w - 1;
        assert(r.frame({finger(0, grab, y)}) == Action::None);
        assert(r.frame({finger(0, grab, y)}, LONG_PRESS_MS + 1) == Action::None);
        assert(r.gesture.selectedIndex() == -1 && r.view.start() == 300);
        assert(r.frame({finger(0, grab + 30, y)}) == Action::Redraw);
        assert(Ui::historyThumb(r.view).x == thumb.x + 30);
        assert(r.gesture.frameInterval() == DRAG_FRAME_MS);
        assert(r.frame({finger(0, grab, y)}) == Action::Redraw && r.view.start() == 300);
        assert(r.frame({finger(0, left, y)}) == Action::Redraw && r.view.start() == 0);
        assert(r.frame({finger(0, right, y)}) == Action::Redraw);
        assert(r.view.start() == MAX_POINTS - span && r.view.span() == span);
        assert(r.frame({}) == Action::None && !r.gesture.active());

        const int mid = left + Ui::History.w / 2;
        assert(r.frame({finger(0, mid, y)}) == Action::Redraw);
        const auto moved = Ui::historyThumb(r.view);
        assert(moved.x + moved.w / 2 == mid);
        r.frame({});
        assert(r.frame({finger(0, left, y)}) == Action::Redraw && r.view.start() == 0);
        r.frame({});
        assert(r.frame({finger(0, right, y)}) == Action::Redraw && r.view.start() == MAX_POINTS - span);
        r.frame({});
    }

    for (int total : {0, 1, 40, 200}) {
        Replay r(200, total);
        assert(r.frame({finger(0, left, y)}) == Action::None);
        assert(r.frame({finger(0, right, y)}) == Action::None);
        assert(r.frame({}) == Action::None && r.view.start() == 0);
    }
    // 仅一笔样本在窗口外时仍应能从末尾切换到开头。
    Replay almostFull(CHART_MAX_VISIBLE_POINTS, CHART_MAX_VISIBLE_POINTS + 1);
    assert(almostFull.view.start() == 1);
    assert(almostFull.frame({finger(0, left, y)}) == Action::Redraw);
    assert(almostFull.view.start() == 0);
    almostFull.frame({});
    assert(almostFull.frame({finger(0, right, y)}) == Action::Redraw);
    assert(almostFull.view.start() == 1);

    Replay r;
    r.state = STATE_RUNNING;
    assert(r.frame({finger(0, left, y)}) == Action::None && r.view.start() == 300);
    r.frame({});
    r.state = STATE_PAUSED;
    r.frame({finger(0, left - 1, y)});
    r.frame({finger(0, right, y)}, LONG_PRESS_MS + 1);
    assert(r.gesture.selectedIndex() == -1 && r.view.start() == 300);
    r.frame({});
    r.frame({finger(0, left, y)});
    r.frame({finger(0, 500), finger(1, 800)});
    r.frame({finger(0, 200), finger(1, 1100)});
    r.frame({finger(0, right, y)});
    assert(r.frame({}) == Action::None && r.view.start() == 0 && r.view.span() == 200);
}

} // namespace

void testGesture() {
    checkRelease(0);
    checkRelease(1);
    for (int step : {1, 4, 5, 6, 7, 9, 10, 19, 30, 180}) checkPinch(step);
    checkLimits();
    checkHoldAndDrag();
    checkButtons();
    checkHistory();
    puts("通过 两种抬指顺序、10 种缩放速度、触点交换与丢失、长按、拖动、按钮防误触和历史定位");
}

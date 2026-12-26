#include <cassert>
#include "gesture.h"

namespace {
using Action = PausedGesture::Action;
using Point = m5gfx::touch_point_t;

Point finger(int id, int x, int y = 330) {
    return {(int16_t)(SCREEN_H - 1 - y), (int16_t)x, 10, (uint16_t)id};
}

struct Replay {
    m5gfx::LGFX_Device display;
    m5::Touch_Class touch{};
    PausedGesture gesture;
    ChartViewport view;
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
        return gesture.update(touch, now, view);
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
    assert(r.frame({}) == Action::Resume);
}

} // namespace

void testGesture() {
    checkRelease(0);
    checkRelease(1);
    for (int step : {1, 4, 5, 6, 7, 9, 10, 19, 30, 180}) checkPinch(step);
    checkLimits();
    checkHoldAndDrag();
    puts("通过 两种抬指顺序、10 种缩放速度、触点交换与丢失、长按、拖动和继续记录");
}

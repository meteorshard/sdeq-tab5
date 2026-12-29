#include <cassert>
#include <M5Unified.h>
#include "chart_view.h"
#include "robot_view.h"

namespace {

void checkHistory() {
    ChartData data;
    assert(std::isnan(data.last()));
    for (int i = 0; i < MAX_POINTS * 3 + 137; ++i) {
        data.append((float)i);
        assert(data.count() == std::min(MAX_POINTS, i + 1));
        assert(data.last() == i);
    }
    for (int i = 0; i < MAX_POINTS; ++i) assert(data.at(i) == MAX_POINTS * 2 + 137 + i);
    assert(std::isnan(data.at(-1)) && std::isnan(data.at(MAX_POINTS)));

    data.reset();
    assert(data.count() == 0 && std::isnan(data.last()));
    for (int i = 0; i < MAX_POINTS * 2; ++i) data.append(-110.0f);
    assert(data.at(0) == -110.0f && data.last() == -110.0f);
}

void checkCoordinates() {
    ChartViewport view;
    assert(view.indexAtX(100) == -1);
    int checks = 0;
    for (int span = 1; span <= CHART_MAX_VISIBLE_POINTS; ++span) {
        view.followLatest(span);
        view.zoomAt(span, 0, CHART_X);
        assert(view.start() == 0 && view.span() == span);
        int prev = CHART_X - 1;
        for (int i = 0; i < span; ++i) {
            const int x = view.xForSlot(i);
            assert(x > prev && x <= CHART_X + CHART_W);
            assert(view.indexAtX(x) == i);
            prev = x;
            ++checks;
        }
        assert(view.indexAtX(0) == 0 && view.indexAtX(SCREEN_W) == span - 1);
    }
    printf("通过 %d 次横坐标往返检查\n", checks);
}

void checkScale(float first, float last, int minimum, int maximum) {
    ChartData data;
    data.append(first);
    data.append(last);
    ChartViewport view;
    view.followLatest(data.count());
    const auto scale = view.scale(data);
    assert(scale.minimum == minimum && scale.maximum == maximum);
    assert(scale.peak == std::max(first, last));

    M5Canvas cv(&M5.Display);
    ChartView::render(cv, STATE_PAUSED, 0, data, view, 0);
    const int top = CHART_Y - CHART_H;
    int zero_lines = 0;
    for (const auto& line : cv.lines) {
        if (line.y1 < STATUS_H && line.y2 < STATUS_H) continue; // 顶栏波形标志
        assert(line.y1 >= top && line.y1 <= CHART_Y && line.y2 >= top && line.y2 <= CHART_Y);
        assert(line.x1 >= CHART_X && line.x2 <= CHART_X + CHART_W);
        if (line.color == COLOR_ZERO) {
            assert(line.y1 == scale.yForValue(0) && line.y1 == line.y2);
            ++zero_lines;
        }
    }
    assert(zero_lines == 1);
    int zero_labels = 0;
    int last_y = CHART_Y + 40;
    for (const auto& label : cv.texts) {
        if (label.y < STATUS_H || label.y >= Ui::History.y) continue;
        assert(label.x + label.w < CHART_X && label.x >= 0);
        assert(label.y + label.h <= Ui::History.y);
        if (label.value == "0") ++zero_labels;
        else {
            assert(last_y - label.y > label.h);
            last_y = label.y;
        }
    }
    assert(zero_labels <= 1);
    if (minimum == 0 || maximum == 0) assert(zero_labels == 1);
}

void checkVisibleRange() {
    // 一个窗口外的极值不能改变当前窗口的缩放。
    ChartData data;
    data.append(-360.0f);
    for (int i = 0; i < CHART_VISIBLE_POINTS; ++i) data.append(12.0f);
    ChartViewport view;
    view.followLatest(data.count());
    assert(view.scale(data).minimum == 0);
    assert(view.panFrom(view.start(), 100));
    assert(view.scale(data).minimum == -360);
}

void checkReadouts() {
    M5Canvas cv(&M5.Display);
    ChartData data;
    ChartViewport view;
    for (float value : {1.004f, 1.006f, 1.004f, -1.004f, -1.006f, 0.0049f, 0.0051f}) {
        data.append(value);
        view.followLatest(data.count());
        ChartView::render(cv, STATE_PAUSED, 0, data, view, data.count() - 1);
        char expected[16];
        snprintf(expected, sizeof(expected), "%.2f", value);
        int matched = 0;
        for (const auto& label : cv.texts) {
            if ((label.color == COLOR_LINE || label.color == COLOR_PAUSED) && label.value == expected) {
                assert(label.y < STATUS_H);
                ++matched;
            }
        }
        assert(matched == 2);
    }
}

void checkLayout() {
    M5Canvas cv(&M5.Display);
    ChartData data;
    ChartViewport view;
    ChartView::render(cv, STATE_RUNNING, 0, data, view);
    int placeholders = 0;
    for (const auto& label : cv.texts) {
        assert(label.value != "0.00" && label.value != "nan");
        if (label.value == "--") ++placeholders;
    }
    assert(placeholders == 2);
    for (int i = 0; i < MAX_POINTS; ++i) data.append(-400.f);
    view.followLatest(data.count());
    for (auto state : {STATE_IDLE, STATE_CALIBRATING, STATE_RUNNING, STATE_PAUSED, STATE_PAUSING,
                       STATE_CALIBRATION_FAILED, STATE_SENSOR_OFFLINE, STATE_SENSOR_RECOVERED}) {
        ChartView::render(cv, state, 1200, data, view, MAX_POINTS - 1);
        bool has_action = false;
        for (const auto& t : cv.texts) {
            assert(t.x >= 0 && t.y >= 0 && t.x + t.w <= SCREEN_W && t.y + t.h <= SCREEN_H);
            if (Ui::Primary.contains(t.x, t.y)) has_action = true;
            for (const auto& other : cv.texts) {
                if (&t == &other) continue;
                assert(t.x + t.w <= other.x || other.x + other.w <= t.x ||
                       t.y + t.h <= other.y || other.y + other.h <= t.y);
            }
        }
        assert(has_action == Ui::hasPrimary(state));
    }
}

void checkRewardBounds() {
    M5Canvas cv(&M5.Display);
    ChartData data;
    ChartViewport view;
    constexpr int width = CHART_W - RobotView::Lane;
    constexpr int right = CHART_X + width;
    for (float sample : {0.f, 70.f, 100.f, 101.f, 400.f, -400.f, 3200.f}) {
        data.append(sample);
        view.followLatest(data.count());
        const auto scale = view.scale(data, RobotView::Headroom);
        assert(scale.yForValue(scale.peak) >= Ui::Plot.y + RobotView::Headroom);
        assert(view.xForSlot(view.span() - 1, width) == right);
        ChartView::render(cv, STATE_RUNNING, 0, data, view);
        for (const auto& line : cv.lines) {
            if (line.color == COLOR_LINE && line.y1 >= STATUS_H) {
                assert(line.x1 <= right && line.x2 <= right);
            }
        }
        for (const auto& label : cv.texts) {
            if (label.y <= STATUS_H || label.y >= Ui::History.y) continue;
            for (const auto& other : cv.texts) {
                if (&label != &other) assert(abs(label.y - other.y) >= label.h);
            }
        }
    }
    // 在最高、最低两端逐毫秒检查所有动作，不盖住曲线末点和上下栏。
    using namespace RewardTiming;
    for (int y : {Ui::Plot.y + RobotView::Headroom, CHART_Y}) {
        for (auto kind : {Reward::Coin, Reward::Mushroom}) {
            const uint32_t duration = kind == Reward::Coin ? CoinMs : MushroomMs;
            for (uint32_t t = 0; t < duration; ++t) {
                cv.rects.clear();
                RobotView::draw(cv, right, y, {kind, t, kind == Reward::Mushroom && t >= GrowMs});
                assert(!cv.rects.empty());
                for (const auto& r : cv.rects) {
                    assert(r.x > right + 6 && r.x + r.w <= SCREEN_W);
                    assert(r.y >= STATUS_H && r.y + r.h <= Ui::History.y);
                }
            }
        }
    }
}

} // namespace

void testChart() {
    checkHistory();
    checkCoordinates();
    checkScale(-110, -109, -110, 0);
    checkScale(-255.1f, -123.2f, -256, 0);
    checkScale(-0.1f, 0.1f, -1, 99);
    checkScale(-20, 120, -20, 120);
    checkScale(0, 0, 0, 100);
    checkScale(101, 140.2f, 0, 141);
    checkVisibleRange();
    checkReadouts();
    checkLayout();
    checkRewardBounds();
    puts("通过 环形缓冲回绕、负压与跨零刻度、窗口峰值、双读数舍入和文本布局");
}

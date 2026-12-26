#include <cassert>
#include "chart_view.h"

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

    M5Canvas cv(&M5.Display);
    ChartView::render(cv, STATE_PAUSED, 0, data, view, 0);
    const int top = CHART_Y - CHART_H;
    int zero_lines = 0;
    for (const auto& line : cv.lines) {
        assert(line.y1 >= top && line.y1 <= CHART_Y && line.y2 >= top && line.y2 <= CHART_Y);
        if (line.color == COLOR_ZERO) {
            assert(line.y1 == scale.yForValue(0) && line.y1 == line.y2);
            ++zero_lines;
        }
    }
    assert(zero_lines == (minimum < 0 ? 1 : 0));
    int zero_labels = 0;
    for (const auto& label : cv.texts) {
        if (label.x != 2) continue;
        assert(label.y >= top && label.y + 16 <= CHART_Y);
        if (label.value == "0") ++zero_labels;
    }
    assert(zero_labels <= 1);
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

void checkBubbles() {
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
            if ((label.color == COLOR_CURRENT || label.color == COLOR_PAUSED) && label.value == expected) {
                ++matched;
            }
        }
        assert(matched == 2);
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
    checkBubbles();
    puts("通过 环形缓冲回绕、负压与跨零刻度、可视范围、气泡舍入");
}

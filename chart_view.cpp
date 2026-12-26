#include "chart_view.h"
#include "config.h"
#include <stdio.h>

namespace {

int     s_cached_display_max = 0;
int     s_cached_display_min = 0;
char    s_label_max_text[16] = "0";
char    s_label_min_text[16] = "0";

void updateChartLabelTexts(int display_max_i, int display_min_i) {
    if (display_max_i != s_cached_display_max) {
        s_cached_display_max = display_max_i;
        snprintf(s_label_max_text, sizeof(s_label_max_text), "%d", display_max_i);
    }
    if (display_min_i != s_cached_display_min) {
        s_cached_display_min = display_min_i;
        snprintf(s_label_min_text, sizeof(s_label_min_text), "%d", display_min_i);
    }
}

void drawValueBubble(M5Canvas& cv, float value, int point_x, int point_y, uint32_t color) {
    char text[16];
    snprintf(text, sizeof(text), "%.2f", value);
    const int bubble_pad_x = 14;
    const int bubble_pad_y = 10;
    const int bubble_gap = 14;
    cv.setTextSize(3);
    int text_w = cv.textWidth(text);
    int text_h = 24;
    int bubble_w = text_w + bubble_pad_x * 2;
    int bubble_h = text_h + bubble_pad_y * 2;

    int bubble_x = point_x + bubble_gap;
    if (bubble_x + bubble_w > CHART_X + CHART_W) {
        bubble_x = point_x - bubble_gap - bubble_w;
    }
    if (bubble_x < CHART_X + 4) bubble_x = CHART_X + 4;

    int bubble_y = point_y - bubble_h / 2;
    if (bubble_y < CHART_Y - CHART_H + 4) bubble_y = CHART_Y - CHART_H + 4;
    if (bubble_y + bubble_h > CHART_Y - 4) bubble_y = CHART_Y - 4 - bubble_h;

    cv.drawRoundRect(bubble_x, bubble_y, bubble_w, bubble_h, 8, color);
    cv.fillRoundRect(bubble_x + 1, bubble_y + 1, bubble_w - 2, bubble_h - 2, 8, COLOR_BG);
    cv.setTextColor(color, COLOR_BG);
    cv.drawString(text, bubble_x + bubble_pad_x, bubble_y + bubble_pad_y);
}

void drawDashedVerticalLine(M5Canvas& cv, int x, int y0, int y1, uint32_t color) {
    const int dash = 10;
    const int gap = 7;
    for (int y = y0; y <= y1; y += dash + gap) {
        int y_end = y + dash;
        if (y_end > y1) y_end = y1;
        cv.drawLine(x, y, x, y_end, color);
    }
}

void renderStatusBar(M5Canvas& cv, AppState state, int elapsed_ms) {
    cv.setTextSize(3);
    cv.setTextColor(COLOR_AXIS, COLOR_BG);
    if (state == STATE_IDLE) {
        cv.drawString("Tap anywhere to Start", 10, 20);
    } else if (state == STATE_RUNNING) {
        cv.drawString("Recording...", 10, 20);
    } else if (state == STATE_PAUSING) {
        cv.drawString("Pausing...", 10, 20);
    } else if (state == STATE_PAUSED) {
        cv.setTextColor(COLOR_PAUSED, COLOR_BG);
        cv.drawString("Paused. Swipe, pinch or hold to inspect", 10, 20);
    } else if (state == STATE_CALIBRATION_FAILED) {
        cv.setTextColor(COLOR_ERROR, COLOR_BG);
        cv.drawString("Calibration failed. Check sensor and tap to retry.", 10, 20);
    } else if (state == STATE_SENSOR_OFFLINE) {
        cv.setTextColor(COLOR_ERROR, COLOR_BG);
        cv.drawString("Sensor offline. Recording paused. Retrying...", 10, 20);
    } else if (state == STATE_SENSOR_RECOVERED) {
        cv.setTextColor(COLOR_CALIB, COLOR_BG);
        cv.drawString("Sensor back. Tap to recalibrate and start a new recording.", 10, 20);
    } else if (state == STATE_CALIBRATING) {
        int secs_left = (int)((CALIB_DURATION_MS - elapsed_ms + 999) / 1000);
        if (secs_left < 0) secs_left = 0;
        char buf[32];
        snprintf(buf, sizeof(buf), "Calibrating...  %d", secs_left);
        cv.setTextColor(COLOR_CALIB, COLOR_BG);
        cv.drawString(buf, 10, 20);
    }
}

void renderCalibrationView(M5Canvas& cv, int elapsed_ms) {
    int bar_w = CHART_W;
    int bar_x = (SCREEN_W - bar_w) / 2;
    int bar_y = SCREEN_H / 2 - 10;
    int bar_h = 20;
    int filled = (int)((float)elapsed_ms / CALIB_DURATION_MS * bar_w);
    if (filled > bar_w) filled = bar_w;
    cv.drawRect(bar_x, bar_y, bar_w, bar_h, COLOR_AXIS);
    if (filled > 1) {
        cv.fillRect(bar_x + 1, bar_y + 1, filled - 1, bar_h - 2, COLOR_CALIB);
    }
}

void renderChart(M5Canvas& cv, const ChartData& data, const ChartViewport& view, int selected_index) {
    const int top = CHART_Y - CHART_H;
    cv.drawLine(CHART_X, top, CHART_X, CHART_Y, COLOR_AXIS);
    cv.drawLine(CHART_X, CHART_Y, CHART_X + CHART_W, CHART_Y, COLOR_AXIS);
    if (view.span() == 0 || view.start() + view.span() > data.count()) return;

    const ChartScale scale = view.scale(data);
    cv.setTextSize(2);
    cv.setTextColor(COLOR_AXIS, COLOR_BG);
    if (scale.minimum < 0) {
        const int y = scale.yForValue(0.0f);
        cv.drawLine(CHART_X, y, CHART_X + CHART_W, y, COLOR_ZERO);
        // 零点在端点附近时只保留端点刻度，避免两个数字叠在一起。
        if (y >= top + 28 && y <= CHART_Y - 28) cv.drawString("0", 2, y - 8);
    }
    updateChartLabelTexts(scale.maximum, scale.minimum);
    cv.drawString(s_label_max_text, 2, top);
    cv.drawString(s_label_min_text, 2, CHART_Y - 20);

    int x = view.xForSlot(0);
    float value = data.at(view.start());
    int y = scale.yForValue(value);
    for (int i = 1; i < view.span(); ++i) {
        value = data.at(view.start() + i);
        const int next_x = view.xForSlot(i);
        const int next_y = scale.yForValue(value);
        cv.drawLine(x, y, next_x, next_y, COLOR_LINE);
        x = next_x;
        y = next_y;
    }
    cv.fillRect(x - 3, y - 3, 7, 7, COLOR_CURRENT);

    if (selected_index < view.start() || selected_index >= view.start() + view.span()) {
        drawValueBubble(cv, value, x, y, COLOR_CURRENT);
        return;
    }

    const float selected = data.at(selected_index);
    const int selected_x = view.xForSlot(selected_index - view.start());
    const int selected_y = scale.yForValue(selected);
    drawDashedVerticalLine(cv, selected_x, top, CHART_Y, COLOR_PAUSED);
    cv.fillRect(selected_x - 5, selected_y - 5, 11, 11, COLOR_PAUSED);
    drawValueBubble(cv, value, x, y, COLOR_CURRENT);
    drawValueBubble(cv, selected, selected_x, selected_y, COLOR_PAUSED);
}

void renderResumeButton(M5Canvas& cv) {
    cv.fillRoundRect(RESUME_BTN_X, RESUME_BTN_Y, RESUME_BTN_W, RESUME_BTN_H, 8, COLOR_BUTTON);
    cv.drawRoundRect(RESUME_BTN_X, RESUME_BTN_Y, RESUME_BTN_W, RESUME_BTN_H, 8, COLOR_AXIS);
    cv.setTextSize(3);
    cv.setTextColor(COLOR_AXIS, COLOR_BUTTON);
    const char* label = "Resume";
    int text_x = RESUME_BTN_X + (RESUME_BTN_W - cv.textWidth(label)) / 2;
    int text_y = RESUME_BTN_Y + 16;
    cv.drawString(label, text_x, text_y);
}

} // namespace

void ChartView::render(M5Canvas& cv, AppState state, int elapsed_ms, const ChartData& data,
                       const ChartViewport& view, int selected_index) {
    cv.fillScreen(COLOR_BG);
    renderStatusBar(cv, state, elapsed_ms);
    if (state == STATE_CALIBRATING) {
        renderCalibrationView(cv, elapsed_ms);
        return;
    }
    renderChart(cv, data, view, state == STATE_PAUSED ? selected_index : -1);
    if (state == STATE_PAUSED) renderResumeButton(cv);
}

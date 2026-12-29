#include "chart_view.h"
#include "robot_view.h"
#include <stdio.h>
#ifdef SDEQ_SUBSET_FONT
#include "sdeq_font.h"
#else
static const auto& sdeqFont = lgfx::fonts::efontCN_24_b;
#endif

namespace {

using namespace lgfx::fonts;
constexpr int Center = SCREEN_W / 2;
constexpr int Footer = Ui::History.y;
constexpr int Top = Ui::Plot.y;

void type(M5Canvas& cv, const lgfx::IFont& font, uint32_t ink, float size = 1) {
    cv.setFont(&font);
    cv.setTextSize(size);
    cv.setTextColor(ink);  // 实色底已由面板绘制，字形只写前景像素。
}

void centered(M5Canvas& cv, const char* text, int y) {
    cv.drawString(text, Center - cv.textWidth(text) / 2, y);
}

struct Status {
    const char* label;
    const char* action;
    uint32_t color;
};

Status statusFor(AppState state) {
    switch (state) {
        case STATE_IDLE:               return {"准备就绪", "归零并记录", COLOR_LINE};
        case STATE_CALIBRATING:        return {"正在归零", nullptr, COLOR_LINE};
        case STATE_RUNNING:            return {"正在记录", "暂停记录", COLOR_LINE};
        case STATE_PAUSING:            return {"正在暂停", nullptr, COLOR_PAUSED};
        case STATE_PAUSED:             return {"已暂停", "继续记录", COLOR_PAUSED};
        case STATE_SENSOR_OFFLINE:     return {"传感器离线", nullptr, COLOR_ERROR};
        case STATE_SENSOR_RECOVERED:   return {"传感器已连接", "重新归零", COLOR_LINE};
        case STATE_CALIBRATION_FAILED: return {"归零失败", "重试归零", COLOR_ERROR};
    }
    return {"", nullptr, COLOR_MUTED};
}

enum class Icon { Zero, Pause, Play, Latest };

void button(M5Canvas& cv, Ui::Rect rect, const char* label, Icon icon, bool pressed) {
    const bool primary = icon != Icon::Latest;
    const uint32_t bg = primary ? (pressed ? COLOR_PRESSED : COLOR_LINE)
                                : (pressed ? COLOR_GRID : COLOR_PANEL);
    const uint32_t ink = primary ? COLOR_BG : COLOR_TEXT;
    cv.fillRoundRect(rect.x, rect.y, rect.w, rect.h, 6, bg);
    if (!primary) cv.drawRoundRect(rect.x, rect.y, rect.w, rect.h, 6, COLOR_ZERO);
    type(cv, sdeqFont, ink, 1.25f);
    const int x = rect.x + (rect.w - cv.textWidth(label) - 38) / 2;
    const int y = rect.y + rect.h / 2;
    if (icon == Icon::Pause) {
        cv.fillRect(x, y - 12, 7, 24, ink);
        cv.fillRect(x + 13, y - 12, 7, 24, ink);
    } else if (icon == Icon::Zero) {
        cv.drawCircle(x + 10, y, 12, ink);
        cv.drawCircle(x + 10, y, 11, ink);
        cv.fillCircle(x + 10, y, 4, ink);
    } else {
        cv.fillTriangle(x, y - 13, x, y + 13, x + 19, y, ink);
        if (icon == Icon::Latest) cv.fillRect(x + 21, y - 12, 4, 24, ink);
    }
    cv.drawString(label, x + 38, y - 15);
}

void instrument(M5Canvas& cv, AppState state, Ui::Button pressed) {
    const Status status = statusFor(state);
    cv.fillRect(0, 0, SCREEN_W, STATUS_H, COLOR_PANEL);
    cv.fillRect(0, STATUS_H - 1, SCREEN_W, 1, COLOR_GRID);
    cv.fillRect(0, Footer, SCREEN_W, SCREEN_H - Footer, COLOR_PANEL);
    cv.fillRect(0, Footer, SCREEN_W, 1, COLOR_GRID);

    constexpr int mark[][2] = {{24, 45}, {34, 45}, {40, 31}, {48, 56},
                               {56, 25}, {64, 48}, {68, 41}, {78, 41}};
    for (size_t i = 1; i < sizeof(mark) / sizeof(mark[0]); ++i) {
        const int* a = mark[i - 1];
        const int* b = mark[i];
        const bool flat = a[1] == b[1];
        for (int j = -1; j <= 1; ++j) {
            const int dx = flat ? 0 : j;
            const int dy = flat ? j : 0;
            cv.drawLine(a[0] + dx, a[1] + dy, b[0] + dx, b[1] + dy, COLOR_LINE);
        }
    }
    type(cv, FreeSansBold18pt7b, COLOR_TEXT);
    cv.drawString("SDEQ", 94, 27);
    if (state == STATE_PAUSED || state == STATE_PAUSING) {
        cv.fillRect(28, 76, 5, 17, status.color);
        cv.fillRect(38, 76, 5, 17, status.color);
    } else {
        cv.fillCircle(35, 84, 7, status.color);
    }
    type(cv, sdeqFont, status.color);
    cv.drawString(status.label, 57, 72);
    if (status.action) {
        const auto icon = state == STATE_RUNNING ? Icon::Pause :
                          state == STATE_PAUSED ? Icon::Play : Icon::Zero;
        button(cv, Ui::Primary, status.action, icon, pressed == Ui::Button::Primary);
    }
}

void setupPanel(M5Canvas& cv, AppState state, int elapsed) {
    const bool failed = state == STATE_CALIBRATION_FAILED;
    const bool busy = state == STATE_CALIBRATING;
    type(cv, sdeqFont, COLOR_TEXT, 1.25f);
    centered(cv, "相对压力记录仪", 45);

    const uint32_t accent = failed ? COLOR_ERROR : COLOR_LINE;
    if (busy) {
        const int done = std::clamp(elapsed, 0, CALIB_DURATION_MS);
        const int tenths = (CALIB_DURATION_MS - done + 99) / 100;
        char text[20];
        snprintf(text, sizeof(text), "%d.%d s", tenths / 10, tenths % 10);
        type(cv, FreeSansBold24pt7b, accent, 1.5f);
        centered(cv, text, 228);
        constexpr int width = 648;
        cv.fillRect(Center - width / 2, 340, width, 12, COLOR_GRID);
        const int fill = width * done / CALIB_DURATION_MS;
        if (fill) cv.fillRect(Center - width / 2, 340, fill, 12, accent);
    } else {
        // 归零前只画基准刻线，避免把装饰波形误读为测量结果。
        cv.fillRect(Center - 300, 307, 600, 2, COLOR_ZERO);
        for (int i = -12; i <= 12; ++i) {
            const int h = i % 4 == 0 ? 24 : 9;
            cv.fillRect(Center + i * 24, 307 - h, 2, h, COLOR_MUTED);
        }
        cv.fillCircle(Center, 308, 40, COLOR_BG);
        cv.fillCircle(Center, 308, 32, accent);
        cv.fillCircle(Center, 308, 29, COLOR_BG);
        if (failed) {
            cv.fillRect(Center - 3, 291, 6, 22, accent);
            cv.fillCircle(Center, 321, 3, accent);
        } else {
            cv.fillRect(Center - 16, 306, 32, 4, accent);
            cv.fillCircle(Center, 308, 6, accent);
        }
    }
    type(cv, sdeqFont, COLOR_TEXT, 1.5f);
    centered(cv, failed ? "未能完成归零" : "请保持基准压力稳定", 393);
    type(cv, sdeqFont, COLOR_MUTED);
    if (failed) centered(cv, "请检查传感器连接，保持压力稳定后重试", 464);
    else if (busy) centered(cv, "归零完成后自动开始记录", 464);
    else {
        char text[80];
        snprintf(text, sizeof(text), "归零需要 %d 秒，完成后自动记录", CALIB_DURATION_MS / 1000);
        centered(cv, text, 464);
    }
    cv.drawString("传感器  Grove I2C", 24, 658);
    char range[48];
    snprintf(range, sizeof(range), "量程  %d-%d hPa", P_MIN / 100, P_MAX / 100);
    cv.drawString(range, SCREEN_W - 24 - cv.textWidth(range), 658);
}

void readout(M5Canvas& cv, int x, const char* title, float value, uint32_t color,
             bool main, bool valid) {
    type(cv, sdeqFont, COLOR_MUTED);
    cv.drawString(title, x, 13);
    char text[24] = "--";
    if (valid) snprintf(text, sizeof(text), "%.2f", value);
    type(cv, FreeSansBold24pt7b, color, main ? 1.5f : 1.f);
    cv.drawString(text, x, main ? 45 : 63);
    const int unit_x = x + cv.textWidth(text) + 12;
    type(cv, FreeSansBold12pt7b, COLOR_MUTED);
    cv.drawString("hPa", unit_x, 78);
}

void rewardGuide(M5Canvas& cv, Reward kind, int value, int y, int right) {
    const bool coin = kind == Reward::Coin;
    const uint32_t color = coin ? RobotView::Gold : RobotView::Violet;
    RobotView::badge(cv, kind, 25, y);
    char text[12];
    snprintf(text, sizeof(text), "%d", value);
    type(cv, FreeSansBold12pt7b, color);
    cv.drawString(text, CHART_X - 14 - cv.textWidth(text), y - 12);
    for (int x = CHART_X; x < right; x += 32) {
        cv.fillRect(x, y, std::min(13, right - x), 1, coin ? 0x5B4928U : 0x49345EU);
    }
}

void grid(M5Canvas& cv, const ChartScale& scale, bool live, int width) {
    const int right = CHART_X + width;
    for (int i = 0; i <= 5; ++i) {
        const int x = CHART_X + i * width / 5;
        cv.drawLine(x, Top, x, CHART_Y, COLOR_GRID);
    }
    // 刻度对应整数压力值，避免把舍入后的数字标到错误的位置。
    const int zero_y = scale.yForValue(0);
    const int coin_y = scale.yForValue(COIN_HPA);
    const int mushroom_y = scale.yForValue(MUSHROOM_HPA);
    // 极端量程下优先保留零点和端点，阈值文字有足够空间才画。
    const bool show_coin = live && coin_y >= Top + 30 && zero_y - coin_y >= 30;
    const bool show_mushroom = live && mushroom_y >= Top + 30 &&
                               (show_coin ? coin_y : zero_y) - mushroom_y >= 30;
    type(cv, FreeSansBold12pt7b, COLOR_MUTED);
    for (int i = 0; i <= 4; ++i) {
        const int value = scale.minimum + ((scale.maximum - scale.minimum) * i + 2) / 4;
        const int y = scale.yForValue(value);
        if (i > 0 && i < 4 && (abs(y - zero_y) < 30 ||
            (show_coin && abs(y - coin_y) < 40) ||
            (show_mushroom && abs(y - mushroom_y) < 40))) continue;
        if (value == 0) continue;
        cv.drawLine(CHART_X, y, right, y, COLOR_GRID);
        char text[16];
        snprintf(text, sizeof(text), "%d", value);
        cv.drawString(text, CHART_X - 14 - cv.textWidth(text), y - 12);
    }
    cv.drawLine(CHART_X, zero_y, right, zero_y, COLOR_ZERO);
    if (scale.minimum == 0 || scale.maximum == 0 ||
        (zero_y >= Top + 30 && zero_y <= CHART_Y - 30)) {
        cv.drawString("0", CHART_X - 14 - cv.textWidth("0"), zero_y - 12);
    }
    if (show_coin) rewardGuide(cv, Reward::Coin, COIN_HPA, coin_y, right);
    if (show_mushroom) rewardGuide(cv, Reward::Mushroom, MUSHROOM_HPA, mushroom_y, right);
}

void trace(M5Canvas& cv, const ChartData& data, const ChartViewport& view,
           const ChartScale& scale, int selected, int width) {
    int x = view.xForSlot(0, width);
    int y = scale.yForValue(data.at(view.start()));
    for (int i = 1; i < view.span(); ++i) {
        const int nx = view.xForSlot(i, width);
        const int ny = scale.yForValue(data.at(view.start() + i));
        cv.drawLine(x, y, nx, ny, COLOR_LINE);
        // 密集窗口每列只有一个样本时只描一次，避免覆盖相邻的峰谷。
        if (nx - x > 1) {
            if (abs(ny - y) > nx - x) {
                cv.drawLine(x + 1, y, std::min(nx + 1, CHART_X + width), ny, COLOR_LINE);
            } else {
                const int dy = y == CHART_Y || ny == CHART_Y ? -1 : 1;
                cv.drawLine(x, std::max(Top, y + dy), nx, std::max(Top, ny + dy), COLOR_LINE);
            }
        }
        x = nx;
        y = ny;
    }
    cv.fillCircle(x, y, 6, COLOR_LINE);

    if (selected < 0) return;
    x = view.xForSlot(selected - view.start(), width);
    y = scale.yForValue(data.at(selected));
    for (int top = Top; top <= CHART_Y; top += 17) {
        cv.fillRect(x - 1, top, 2, std::min(10, CHART_Y - top + 1), COLOR_PAUSED);
    }
    cv.fillCircle(x, y, 10, COLOR_PAUSED);
    cv.fillCircle(x, y, 6, COLOR_BG);
}

void history(M5Canvas& cv, AppState state, const ChartViewport& view, Ui::Button pressed) {
    const bool paused = state == STATE_PAUSED;
    type(cv, sdeqFont, COLOR_TEXT);
    if (view.span() == 0) {
        cv.drawString(paused ? "暂无记录" : "等待首个样本", 24, 658);
        return;
    }
    char text[64];
    snprintf(text, sizeof(text), "样本 %d-%d / %d", view.start() + 1,
             view.start() + view.span(), view.total());
    cv.drawString(text, 24, 638);
    type(cv, sdeqFont, COLOR_MUTED);
    cv.drawString(paused ? "拖动平移   双指缩放   长按查值" : "暂停后可查看历史", 24, 678);

    const auto thumb = Ui::historyThumb(view);
    cv.fillRect(Ui::History.x, thumb.y + 3, Ui::History.w, thumb.h - 6, COLOR_GRID);
    cv.fillRect(thumb.x, thumb.y, thumb.w, thumb.h, paused ? COLOR_LINE : COLOR_ZERO);
    if (paused && view.total() > view.span()) {
        for (int i = -1; i <= 1; ++i) {
            cv.fillRect(thumb.x + thumb.w / 2 + i * 5, thumb.y + 4, 2, 10, COLOR_BG);
        }
    }
    if (paused && Ui::canJump(view)) {
        button(cv, Ui::Latest, "回到最新", Icon::Latest, pressed == Ui::Button::Latest);
    } else {
        snprintf(text, sizeof(text), "最新 %d 点", view.span());
        cv.drawString(text, SCREEN_W - 24 - cv.textWidth(text), 658);
    }
}

void sensorNotice(M5Canvas& cv, AppState state, bool has_data) {
    const bool offline = state == STATE_SENSOR_OFFLINE;
    type(cv, sdeqFont, state == STATE_SENSOR_RECOVERED ? COLOR_LINE : COLOR_ERROR);
    cv.drawString(offline ? "请检查传感器连接，正在自动重试" :
                  state == STATE_SENSOR_RECOVERED ? "请保持基准压力稳定，重新归零后开始记录" :
                  "请检查传感器连接，保持压力稳定后重试", 24, 658);
    if (has_data) {
        type(cv, sdeqFont, offline ? COLOR_MUTED : COLOR_PAUSED);
        const char* note = offline ? "记录已冻结" : "归零成功将清空旧记录";
        cv.drawString(note, SCREEN_W - 24 - cv.textWidth(note), 658);
    }
}

void chartPanel(M5Canvas& cv, AppState state, const ChartData& data, const ChartViewport& view,
                int selected_index, Ui::Button pressed, RewardFrame reward) {
    const bool frozen = state == STATE_SENSOR_OFFLINE || state == STATE_SENSOR_RECOVERED ||
                        state == STATE_CALIBRATION_FAILED;
    const int end = view.start() + view.span();
    const bool valid = view.span() > 0 && end <= data.count();
    const bool inspecting = state == STATE_PAUSED && valid &&
                            selected_index >= view.start() && selected_index < end;
    const bool live = state == STATE_RUNNING;
    const int width = live ? CHART_W - RobotView::Lane : CHART_W;
    const ChartScale scale = view.scale(data, live ? RobotView::Headroom : 0);
    const float last = valid ? data.at(end - 1) : 0;
    if (inspecting) {
        char title[48];
        snprintf(title, sizeof(title), "选中样本 #%d", selected_index + 1);
        readout(cv, 304, title, data.at(selected_index), COLOR_PAUSED, true, true);
        readout(cv, 704, "窗口末值", last, COLOR_LINE, false, true);
    } else {
        const char* title = frozen ? "上次记录末值" :
                            state == STATE_PAUSED ? "窗口末值" : "实时相对压力";
        readout(cv, 304, title, last, frozen ? COLOR_TEXT : COLOR_LINE, true, valid);
        readout(cv, 704, "窗口峰值", scale.peak, COLOR_TEXT, false, valid);
    }
    grid(cv, scale, live, width);
    if (valid) {
        trace(cv, data, view, scale, inspecting ? selected_index : -1, width);
        if (live) RobotView::draw(cv, CHART_X + width, scale.yForValue(last), reward);
    }
    if (frozen) sensorNotice(cv, state, valid);
    else history(cv, state, view, pressed);
}

} // namespace

void ChartView::render(M5Canvas& cv, AppState state, int elapsed_ms, const ChartData& data,
                       const ChartViewport& view, int selected_index, Ui::Button pressed, RewardFrame reward) {
    cv.startWrite();
    // 三个区域分别填底色，避免清屏后再次覆盖整个顶栏和底栏。
    cv.fillRect(0, STATUS_H, SCREEN_W, Footer - STATUS_H, COLOR_BG);
    instrument(cv, state, pressed);
    if (state == STATE_IDLE || state == STATE_CALIBRATING ||
        (state == STATE_CALIBRATION_FAILED && data.count() == 0)) {
        setupPanel(cv, state, elapsed_ms);
    } else {
        chartPanel(cv, state, data, view, selected_index, pressed, reward);
    }
    cv.endWrite();
}

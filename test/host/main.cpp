#include <cassert>
#include <M5Unified.h>
#include <Wire.h>
#include "robot_view.h"
#include "ui_layout.h"

void testChart();
void testGesture();
void testMeasurement();
void testRewards();
void setup();
void loop();

namespace {

void run(uint32_t ms) {
    const uint32_t start = millis();
    while (millis() - start < ms) {
        const uint32_t before = millis();
        loop();
        if (before == millis()) ++simulated_ms;
    }
}

m5gfx::touch_point_t finger(int x, int id = 0, int y = 330) {
    return {(int16_t)(SCREEN_H - 1 - y), (int16_t)x, 10, (uint16_t)id};
}

void tap(Ui::Rect rect) {
    M5.Display.points = {finger(rect.x + rect.w / 2, 0, rect.y + rect.h / 2)};
    run(20);
    M5.Display.points.clear();
    run(40);
}

void checkLabel(const char* text) {
    const auto& labels = M5Canvas::last_frame->texts;
    assert(std::any_of(labels.begin(), labels.end(), [text](const auto& label) {
        return label.value == text;
    }));
}

void checkCalibrationCadence() {
    tap(Ui::Primary);
    checkLabel("正在归零");
    const auto& frames = M5Canvas::frame_times;
    const size_t first = frames.size() - 1;  // 排除按钮按下反馈，从松手进入归零时开始计数。
    run(CALIB_DURATION_MS - (millis() - frames[first]));
    checkLabel("正在归零");
    assert(frames.size() > first + 1 && frames.size() - first <= 30);
    for (size_t i = first + 1; i < frames.size(); ++i) {
        assert(frames[i] - frames[i - 1] >= CALIB_FRAME_MS);
    }
    run(1);
    checkLabel("正在记录");
}

void checkPushBusy() {
    const auto triggers = Wire.triggers.size();
    const auto renders = M5Canvas::frame_times.size();
    const int submitted = simulated_submissions;
    simulated_push_busy = true;
    run(100);
    Wire.adc = 655360;  // 从 100 hPa 增至 125 hPa，区分待推画面与补画的新数据。
    run(500);
    assert(Wire.triggers.size() - triggers >= 600 / SENSOR_CONV_MS);
    assert(M5Canvas::frame_times.size() == renders + 1 && simulated_submissions == submitted);
    checkLabel("0.00");
    simulated_push_busy = false;
    run(1);
    // 提交等待中的帧，并立即补画阻塞期间累积的新数据。
    assert(M5Canvas::frame_times.size() == renders + 2 && simulated_submissions == submitted + 2);
    checkLabel("正在记录");
    checkLabel("25.00");

    simulated_push_busy = true;
    run(2 * SENSOR_CONV_MS);
    tap(Ui::Primary);
    checkLabel("已暂停");
    const auto paused = M5Canvas::frame_times.size();
    assert(simulated_submissions == submitted + 2);
    simulated_push_busy = false;
    run(50);
    // 仅提交收尾后的暂停画面，不能再推送旧的记录帧。
    assert(M5Canvas::frame_times.size() == paused && simulated_submissions == submitted + 3);
    checkLabel("已暂停");
}

void checkHistoryNavigation() {
    tap(Ui::History);
    checkLabel("已暂停");
    checkLabel("回到最新");
    checkLabel("0.00");
    tap(Ui::Latest);
    checkLabel("已暂停");
    checkLabel("25.00");
    const int latest = simulated_submissions;
    tap(Ui::Latest);
    assert(simulated_submissions == latest);
}

void checkCadence(bool pinch, bool hold) {
    auto& frames = M5Canvas::frame_times;
    M5.Display.points = {finger(150)};
    if (pinch) M5.Display.points.push_back(finger(1150, 1));
    run(hold ? LONG_PRESS_MS + 50 : 40);
    frames.clear();
    for (int i = 1; i <= 60; ++i) {
        M5.Display.points[0] = finger(150 + i * 10);
        run(10);
    }
    const uint32_t interval = pinch ? PINCH_FRAME_MS : DRAG_FRAME_MS;
    assert(frames.size() >= 600 / interval - 1 && frames.size() <= 600 / interval + 1);
    for (size_t i = 1; i < frames.size(); ++i) assert(frames[i] - frames[i - 1] >= interval);
    printf("模拟 600 ms 连续%s提交 %zu 帧\n", pinch ? "缩放" : hold ? "长按移动" : "平移", frames.size());

    M5.Display.points.clear();
    run(50);
    const auto final_count = frames.size();
    run(1000);
    assert(frames.size() == final_count);
}

struct RobotPixels {
    int gold = 0, violet = 0, faceWidth = 0;
};

RobotPixels robotPixels() {
    RobotPixels result;
    for (const auto& r : M5Canvas::last_frame->rects) {
        if (r.x < CHART_X + CHART_W - RobotView::Lane) continue;  // 排除左侧阈值图标
        if (r.color == RobotView::Gold) ++result.gold;
        if (r.color == RobotView::Violet) ++result.violet;
        if (r.color == 0x36F5FFU) result.faceWidth = std::max(result.faceWidth, r.w);
    }
    return result;
}

void checkLiveRewards() {
    run(2 * SENSOR_CONV_MS);
    const auto small = robotPixels();
    assert(small.faceWidth > 0 && !small.violet);
    const int baseline = Wire.adc;
    Wire.adc += 655360;  // 相对压力一步升至 125 hPa，同时越过两档
    bool coin = false, mushroom = false;
    for (uint32_t t = 0; t < RewardTiming::CoinMs + RewardTiming::GrowMs; t += SENSOR_CONV_MS) {
        run(SENSOR_CONV_MS);
        const auto p = robotPixels();
        // 排除机身金色装饰、单色能量片和两笔画出的闪光。
        if (p.gold > small.gold + 2) coin = true;
        if (p.violet > 2) {
            assert(coin && p.faceWidth == small.faceWidth);
            mushroom = true;
            break;
        }
    }
    assert(mushroom);
    checkLabel("125.00");
    tap(Ui::Primary);
    checkLabel("已暂停");
    const auto paused = robotPixels();
    assert(!paused.faceWidth && !paused.gold && !paused.violet);
    const auto frames = M5Canvas::frame_times.size();
    run(RewardTiming::MushroomMs);
    assert(M5Canvas::frame_times.size() == frames);
    tap(Ui::Primary);
    checkLabel("正在记录");
    const auto resumed = robotPixels();
    assert(resumed.faceWidth == small.faceWidth && resumed.violet > 2);
    run(RewardTiming::MushroomMs);
    assert(robotPixels().faceWidth > small.faceWidth);
    Wire.adc = baseline;
    run(2 * SENSOR_CONV_MS);
    const auto restored = robotPixels();
    assert(restored.faceWidth == small.faceWidth && !restored.violet);
    puts("通过 实时跨档金币与蘑菇、暂停隐藏和续播、成长与回落还原");
}

void testApp() {
    simulated_ms = 100;
    Wire = FakeWire{};
    setup();
    checkLabel("准备就绪");
    tap(Ui::Plot);
    checkLabel("准备就绪");
    assert(Wire.triggers.empty());
    checkCalibrationCadence();
    run(500 * SENSOR_CONV_MS);
    tap(Ui::Plot);
    checkLabel("正在记录");
    checkPushBusy();
    const auto triggers = Wire.triggers.size();
    checkHistoryNavigation();
    checkCadence(false, false);
    checkCadence(false, true);
    checkCadence(true, false);
    assert(Wire.triggers.size() == triggers);
    tap(Ui::Primary);
    checkLabel("正在记录");
    Wire.online = false;
    run(600);
    checkLabel("传感器离线");
    Wire.online = true;
    run(350);
    checkLabel("传感器已连接");
    tap(Ui::Plot);
    checkLabel("传感器已连接");
    checkLabel("25.00");
    tap(Ui::Primary);
    checkLabel("正在归零");
    Wire.short_read = true;
    run(3100);
    checkLabel("归零失败");
    checkLabel("25.00");
    Wire.short_read = false;
    tap(Ui::Plot);
    checkLabel("归零失败");
    checkCalibrationCadence();
    checkLiveRewards();
    puts("通过 归零节流、推屏阻塞时采样与暂停、历史定位、静止零重绘、重连防误触和重试");
}

} // namespace

int main() {
    testChart();
    testGesture();
    testMeasurement();
    testRewards();
    testApp();
}

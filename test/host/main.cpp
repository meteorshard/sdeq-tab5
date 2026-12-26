#include <cassert>
#include <M5Unified.h>
#include <Wire.h>
#include "config.h"

void testChart();
void testGesture();
void testMeasurement();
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

void tap(int x = 500, int y = 330) {
    M5.Display.points = {finger(x, 0, y)};
    run(20);
    M5.Display.points.clear();
    run(40);
}

void checkStatus(const char* text) {
    const auto& labels = M5Canvas::last_frame->texts;
    assert(!labels.empty() && labels.front().value.find(text) != std::string::npos);
    assert(labels.front().value.size() * 18 + 10 <= SCREEN_W);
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

void testApp() {
    simulated_ms = 100;
    Wire = FakeWire{};
    setup();
    checkStatus("Tap anywhere");
    tap();
    checkStatus("Calibrating");
    run(3000 + 500 * SENSOR_CONV_MS);
    checkStatus("Recording");
    tap();
    checkStatus("Paused");
    const auto triggers = Wire.triggers.size();
    checkCadence(false, false);
    checkCadence(false, true);
    checkCadence(true, false);
    assert(Wire.triggers.size() == triggers);
    tap(RESUME_BTN_X + 30, RESUME_BTN_Y + 20);
    checkStatus("Recording");
    Wire.online = false;
    run(600);
    checkStatus("Sensor offline");
    Wire.online = true;
    run(350);
    checkStatus("Tap to recalibrate");
    tap();
    Wire.short_read = true;
    run(3100);
    checkStatus("tap to retry");
    Wire.short_read = false;
    tap();
    run(3100);
    checkStatus("Recording");
    puts("通过 主循环、按需刷新、暂停静止零重绘、重连提示和点击重试");
}

} // namespace

int main() {
    testChart();
    testGesture();
    testMeasurement();
    testApp();
}

// M5Stack Tab5 气压记录仪。Core 1 处理输入、采样和绘制，Core 0 推送上一帧。
#include <M5Unified.h>
#include <utility>
#include "chart_view.h"
#include "gesture.h"
#include "measurement.h"

static Measurement g_measurement;
static ChartViewport g_view;
static Gesture g_gesture;
static PressureRewards g_rewards;
static bool g_frame_dirty = false;
static bool g_frame_pending = false;  // 后台画布已画好，等待 Core 0 归还前台画布
static uint32_t g_last_frame_ms = 0;
static uint32_t g_frame_count = 0;
static uint32_t g_fps_last_ms = 0;

// ── 双 Canvas ping-pong（PSRAM 分配 1.84MB × 2）──────────
M5Canvas g_canvas[2] = { M5Canvas(&M5.Display), M5Canvas(&M5.Display) };
static int g_back  = 0;
static int g_front = 1;

static SemaphoreHandle_t g_sem_render_done;
static SemaphoreHandle_t g_sem_push_done;

// ── Core 0 推送任务 ──────────────────────────────────────
static void taskPush(void*) {
    for (;;) {
        xSemaphoreTake(g_sem_render_done, portMAX_DELAY);
        g_canvas[g_front].pushSprite(0, 0);
        xSemaphoreGive(g_sem_push_done);
        vTaskDelay(1);  // 让出 1ms，避免 IDLE0 饥饿触发 task watchdog
    }
}

static bool trySubmitFrame(uint32_t now) {
    if (xSemaphoreTake(g_sem_push_done, 0) != pdTRUE) return false;
    std::swap(g_back, g_front);
    xSemaphoreGive(g_sem_render_done);
    g_frame_pending = false;

    ++g_frame_count;
    const uint32_t interval = now - g_fps_last_ms;
    if (interval >= 1000) {
        Serial.printf("FPS: %.1f\n", g_frame_count * 1000.0 / interval);
        g_frame_count = 0;
        g_fps_last_ms = now;
    }
    return true;
}

static void displayFrame(uint32_t now) {
    g_last_frame_ms = now;
    const AppState state = g_measurement.state();
    const int elapsed = state == STATE_CALIBRATING ? (int)g_measurement.calibrationElapsed(now) : 0;
    ChartView::render(g_canvas[g_back], state, elapsed, g_measurement.data(), g_view,
                      g_gesture.selectedIndex(), g_gesture.pressed(), g_rewards.frame());
    g_frame_dirty = false;
    g_frame_pending = true;
    trySubmitFrame(now);
}

static void handleTouchInput(AppState state) {
    const auto action = g_gesture.update(M5.Touch, millis(), g_view, state);
    if (action == Gesture::Action::None) return;
    g_frame_dirty = true;
    if (action != Gesture::Action::Primary) return;
    if (state == STATE_RUNNING) g_measurement.requestPause();
    else if (state == STATE_PAUSED) g_measurement.resume();
    else g_measurement.startCalibration();
}

static uint32_t frameInterval(AppState state) {
    if (state == STATE_PAUSED) return g_gesture.frameInterval();
    if (state == STATE_CALIBRATING) return CALIB_FRAME_MS;
    if (state == STATE_RUNNING) return RUNNING_FRAME_MS;
    return 0;
}

void setup() {
    Serial.begin(115200);
    auto cfg = M5.config();
    M5.begin(cfg);

    g_measurement.begin();
    M5.Display.fillScreen(COLOR_BG);

    // 物理竖屏 r=0，pushSprite 走 memcpy 快速路径
    M5.Display.setRotation(0);

    for (int i = 0; i < 2; i++) {
        // 必须与 Panel_DSI 的 rgb565_nonswapped 一致，否则每帧逐像素字节交换极慢
        g_canvas[i].setColorDepth(lgfx::rgb565_nonswapped);
        if (!g_canvas[i].createSprite(SCREEN_H, SCREEN_W)) {
            Serial.println("createSprite failed");
            for (;;) delay(1000);
        }
        g_canvas[i].setRotation(1);  // 逻辑 1280 × 720
    }

    g_sem_render_done = xSemaphoreCreateBinary();
    g_sem_push_done   = xSemaphoreCreateBinary();
    if (!g_sem_render_done || !g_sem_push_done) {
        Serial.println("semaphore create failed");
        for (;;) delay(1000);
    }
    xSemaphoreGive(g_sem_push_done);  // 初始无推送进行中

    if (xTaskCreatePinnedToCore(taskPush, "push", 4096, nullptr, 5, nullptr, 0) != pdPASS) {
        Serial.println("push task create failed");
        for (;;) delay(1000);
    }

    g_fps_last_ms = millis();
    displayFrame(g_fps_last_ms);
}

void loop() {
    M5.update();
    const AppState before = g_measurement.state();
    handleTouchInput(before);
    const bool appended = g_measurement.update();
    const AppState state = g_measurement.state();

    // 暂停收尾也可能跨过阈值。按新样本判断，缓冲写满后 count 仍为定值。
    if (appended) g_rewards.sample(g_measurement.data().last(), millis());
    if (state != before) {
        if (before == STATE_CALIBRATING && state == STATE_RUNNING) g_rewards.reset();
        if (state == STATE_PAUSED) g_rewards.freeze();
        g_gesture.reset();
        g_frame_pending = false;  // 后台未提交的旧状态可直接被新状态覆盖。
    }
    if (state == STATE_PAUSING) {
        vTaskDelay(1);  // 保留当前画面，等最后一个样本就绪再显示暂停状态。
        return;
    }
    if (state != before || appended) {
        g_view.followLatest(g_measurement.data().count());
        g_frame_dirty = true;
    }
    if (state == STATE_CALIBRATING) g_frame_dirty = true;

    const uint32_t now = millis();
    // 推送繁忙时保留画好的帧和后续变化，下一轮继续处理触摸与采样。
    if (g_frame_pending && !trySubmitFrame(now)) {
        vTaskDelay(1);
        return;
    }
    if (g_frame_dirty && (state != before || now - g_last_frame_ms >= frameInterval(state))) {
        displayFrame(now);
    } else {
        const bool busy = state == STATE_RUNNING || state == STATE_CALIBRATING || g_gesture.active();
        vTaskDelay(pdMS_TO_TICKS(busy ? 1 : 5));
    }
}

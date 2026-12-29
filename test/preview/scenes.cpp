#include "chart_view.h"
#include "pressure_rewards.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
// 无硬件时的确定性模拟压力。编号从 1 起，每次加压和回落的斜率不同。
float samplePressure(int sample) {
    const double x = sample - 1259;
    auto gate = [](double t) { return .5 * (1 + std::tanh(t)); };
    auto pulse = [&](double left, double right, double up, double down) {
        return gate((x - left) / up) - gate((x - right) / down);
    };
    const double drift = 3.0 * std::sin(x * .08) + 2.0 * std::sin(x * .029);
    const double fluctuation = .72*std::sin(.62*x) + .24*std::sin(1.19*x) + .34*std::sin(2.62*x);
    double value = 8.5 + drift + fluctuation;
    for (int j = -6; j <= 4; j++) {
        const double start = 232.0*j + 3.6*std::sin(2.24*j);
        value += 49.9 * pulse(start+15, start+51, 6, 9);
        value -= 19.6 * pulse(start+60, start+73, 6, 7);
        value += 78.8 * pulse(start+87, start+126, 9, 10);
        value -= 16.1 * pulse(start+108, start+122, 5.5, 3.1);
        value += 33.1 * pulse(start+137, start+155, 5, 6);
        value += 58.0 * pulse(start+175, start+197, 8, 8);
        value += 23.0 * pulse(start+199, start+217, 7, 4);
    }
    return static_cast<float>(value);
}

void savePng(M5Canvas& cv, const char* output) {
    size_t bytes = 0;
    void* image = cv.createPng(&bytes, 0, 0, SCREEN_W, SCREEN_H);
    if (!image || !bytes) std::abort();
    FILE* file = std::fopen(output, "wb");
    if (!file || std::fwrite(image, 1, bytes, file) != bytes || std::fclose(file)) std::abort();
    std::free(image);
}

// 先保留两次低压脉冲，再分两段加压、保压和泄压。t 为相对首帧的秒数。
float demoPressure(double t) {
    auto rise = [t](double begin, double end) {
        const double u = std::clamp((t - begin) / (end - begin), 0., 1.);
        return u * u * (3 - 2 * u);
    };
    const double base = 8 + 1.6 * std::sin(7 * t) + .45 * std::sin(23 * t);
    return static_cast<float>(base + 36 * (rise(-5.9, -5.1) - rise(-4.8, -4.0))
        + 48 * (rise(-3.4, -2.2) - rise(-1.9, -.7))
        + 74 * rise(.18, 1.22) + 27 * rise(2.16, 3.24) - 101 * rise(4.83, 5.60));
}

void rewardScenes(M5Canvas& cv, bool animation) {
    ChartData data;
    ChartViewport view;
    PressureRewards rewards;
    int captured = 0;
    // 第 0 帧含最新点共 200 个样本。静态图和逐帧演示使用同一段采样历史。
    for (int i = 1 - CHART_VISIBLE_POINTS; i < 180; ++i) {
        const int now = (i + CHART_VISIBLE_POINTS) * SENSOR_CONV_MS;
        const float hpa = demoPressure(i * SENSOR_CONV_MS / 1000.);
        data.append(hpa);
        rewards.sample(hpa, now);
        if (i < 0) continue;

        const auto frame = rewards.frame();
        const char* still = nullptr;
        if (frame.kind == Reward::Coin && frame.elapsed == 416) still = "coin.png";
        if (frame.kind == Reward::Mushroom && frame.elapsed == 512) still = "mushroom.png";
        if (frame.kind == Reward::Mushroom && frame.elapsed == 1152 && frame.large) still = "grown.png";
        if (!animation && !still) continue;

        view.followLatest(data.count());
        ChartView::render(cv, STATE_RUNNING, 0, data, view, -1, Ui::Button::None, frame);
        if (still) {
            savePng(cv, still);
            ++captured;
        }
        if (animation) {
            char path[32];
            std::snprintf(path, sizeof(path), "frames/%04d.png", i);
            savePng(cv, path);
        }
    }
    assert(captured == 3);
}
} // namespace

int main(int argc, char** argv) {
    M5Canvas cv;
    cv.setColorDepth(lgfx::rgb565_nonswapped);
    if (!cv.createSprite(SCREEN_H, SCREEN_W)) return 1;
    cv.setRotation(1);
    ChartData empty, samples;
    ChartViewport blank, latest, review;
    for (int number = 1; number <= 2000; ++number) samples.append(samplePressure(number));
    latest.followLatest(samples.count());
    review = latest;
    review.seek(1259 - 1);
    assert(review.start() + 1 == 1259 && review.start() + review.span() == 1458);
    auto draw = [&](const char* output, AppState state, const ChartData& data,
                    const ChartViewport& view, int elapsedMs = 0, int selectedIndex = -1) {
        ChartView::render(cv, state, elapsedMs, data, view, selectedIndex);
        savePng(cv, output);
    };
    draw("idle.png", STATE_IDLE, empty, blank);
    draw("calibrating.png", STATE_CALIBRATING, empty, blank, 1600);
    draw("running.png", STATE_RUNNING, samples, latest);
    draw("paused.png", STATE_PAUSED, samples, review);
    draw("inspecting.png", STATE_PAUSED, samples, review, 0, 1368 - 1);
    draw("offline.png", STATE_SENSOR_OFFLINE, samples, latest);
    draw("recovered.png", STATE_SENSOR_RECOVERED, samples, latest);
    draw("failed.png", STATE_CALIBRATION_FAILED, samples, latest);
    draw("first-failure.png", STATE_CALIBRATION_FAILED, empty, blank);
    draw("waiting.png", STATE_RUNNING, empty, blank);
    rewardScenes(cv, argc == 2 && std::strcmp(argv[1], "--animation") == 0);
}

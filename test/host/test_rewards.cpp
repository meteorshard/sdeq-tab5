#include <cassert>
#include <cmath>
#include <cstdio>
#include "chart_data.h"
#include "pressure_rewards.h"

namespace {
using namespace RewardTiming;

void expect(const PressureRewards& rewards, Reward kind, uint32_t elapsed = 0, bool large = false) {
    const auto frame = rewards.frame();
    assert(frame.kind == kind && frame.elapsed == elapsed && frame.large == large);
}

void checkThresholds() {
    PressureRewards r;
    r.sample(NAN, 0);
    r.sample(70, 10);
    expect(r, Reward::None);
    r.sample(70.001f, 20);
    expect(r, Reward::Coin);
    r.sample(68.1f, 30);
    r.sample(100, 20 + CoinMs);
    expect(r, Reward::None);
    r.sample(68, 1000);
    r.sample(71, 1010);
    expect(r, Reward::Coin);
    r.sample(100, 1010 + CoinMs);
    expect(r, Reward::None);
    r.sample(100.001f, 2000);
    expect(r, Reward::Mushroom);
    r.sample(98.1f, 2000 + GrowMs - 1);
    expect(r, Reward::Mushroom, GrowMs - 1);
    r.sample(101, 2000 + GrowMs);
    expect(r, Reward::Mushroom, GrowMs, true);
    r.sample(99, 2000 + MushroomMs);
    expect(r, Reward::None, 0, true);
    r.sample(98, 4000);
    expect(r, Reward::None);
    r.sample(101, 4010);
    expect(r, Reward::Mushroom);
    r.sample(90, 4010 + MushroomMs - 1);
    expect(r, Reward::Mushroom, MushroomMs - 1, true);
    r.sample(90, 4010 + MushroomMs);
    expect(r, Reward::None);
}

void checkQueue() {
    PressureRewards r;
    r.sample(110, 0);
    expect(r, Reward::Coin);
    // 反复跨过两档，仍按蘑菇、金币各挂起一次。
    for (uint32_t t = 32; t < 700; t += 64) {
        r.sample(60, t);
        r.sample(110, t + 32);
    }
    r.sample(110, CoinMs + 11);
    expect(r, Reward::Mushroom, 11);
    r.sample(110, CoinMs + GrowMs);
    expect(r, Reward::Mushroom, GrowMs, true);
    constexpr uint32_t coinStart = CoinMs + MushroomMs;
    r.sample(110, coinStart);
    expect(r, Reward::Coin);
    auto dropped = r;
    r.sample(110, coinStart + CoinMs - 1);
    expect(r, Reward::Coin, CoinMs - 1);
    r.sample(110, coinStart + CoinMs);
    expect(r, Reward::None, 0, true);

    // 金币播放期间跌至复位线，再升到回差区也不能恢复大形态。
    dropped.sample(98, coinStart + 32);
    dropped.sample(99, coinStart + CoinMs);
    expect(dropped, Reward::None);
    dropped.sample(110, coinStart + CoinMs + 32);
    expect(dropped, Reward::Mushroom);
}

void checkClockAndReset() {
    PressureRewards r;
    r.sample(110, UINT32_MAX - 31);
    r.sample(110, 0);
    expect(r, Reward::Coin, 32);
    r.freeze();
    r.sample(110, 60000);
    expect(r, Reward::Coin, 32);
    r.sample(110, 60000 + CoinMs - 32);
    expect(r, Reward::Mushroom);
    r.sample(110, 60000 + CoinMs + MushroomMs);
    expect(r, Reward::None, 0, true);
    r.reset();
    expect(r, Reward::None);
    r.sample(110, 70000);
    expect(r, Reward::Coin);
    r.reset();
    r.sample(0, 80000);
    expect(r, Reward::None);
}

void checkRingWrap() {
    ChartData data;
    PressureRewards r;
    for (int i = 0; i <= MAX_POINTS; ++i) {
        data.append(i == MAX_POINTS ? 71.f : 0.f);
        r.sample(data.last(), i * SENSOR_CONV_MS);
    }
    assert(data.count() == MAX_POINTS);
    expect(r, Reward::Coin);
}
} // namespace

void testRewards() {
    checkThresholds();
    checkQueue();
    checkClockAndReset();
    checkRingWrap();
    puts("通过 奖励阈值与回差、双档排队、成长、暂停续播、归零重置和环形回绕");
}

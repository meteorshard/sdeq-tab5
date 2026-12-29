#include "pressure_rewards.h"
#include "config.h"
#include <math.h>

void PressureRewards::advance(uint32_t delta) {
    // 跨越动画边界时把剩余时间传给下一段，最多处理当前段和两个待播奖励。
    while (frame_.kind != Reward::None) {
        const bool mushroom = frame_.kind == Reward::Mushroom;
        const uint32_t left = (mushroom ? RewardTiming::MushroomMs : RewardTiming::CoinMs)
                              - frame_.elapsed;
        if (mushroom && frame_.elapsed < RewardTiming::GrowMs &&
            delta >= RewardTiming::GrowMs - frame_.elapsed) grown_ = true;
        if (delta < left) {
            frame_.elapsed += delta;
            return;
        }
        delta -= left;
        frame_ = {pending_[0], 0, false};
        pending_[0] = pending_[1];
        pending_[1] = Reward::None;
    }
}

void PressureRewards::check(float hpa, float threshold, bool& armed, Reward kind) {
    if (hpa <= threshold - REWARD_HYSTERESIS_HPA) armed = true;
    if (!armed || hpa <= threshold) return;
    armed = false;
    if (frame_.kind == Reward::None) {
        frame_ = {kind, 0, false};
        return;
    }
    // 按触发顺序播放，每种奖励最多等候一次。
    for (auto& slot : pending_) {
        if (slot == kind) return;
        if (slot == Reward::None) {
            slot = kind;
            return;
        }
    }
}

void PressureRewards::sample(float hpa, uint32_t now) {
    if (!isfinite(hpa)) return;
    if (ticking_) advance(now - last_ms_);
    last_ms_ = now;
    ticking_ = true;
    if (hpa <= MUSHROOM_HPA - REWARD_HYSTERESIS_HPA) grown_ = false;
    check(hpa, COIN_HPA, coin_armed_, Reward::Coin);
    check(hpa, MUSHROOM_HPA, mushroom_armed_, Reward::Mushroom);
    frame_.large = frame_.kind == Reward::Mushroom ? frame_.elapsed >= RewardTiming::GrowMs
                                                   : frame_.kind == Reward::None && grown_;
}

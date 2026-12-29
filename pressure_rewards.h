#pragma once
#include <stdint.h>

namespace RewardTiming {
constexpr uint32_t CoinMs = 768;
constexpr uint32_t MushroomMs = 1760;
constexpr uint32_t GrowMs = 864;
}

enum class Reward { None, Coin, Mushroom };

struct RewardFrame {
    Reward kind = Reward::None;
    uint32_t elapsed = 0;
    bool large = false;
};

class PressureRewards {
public:
    void sample(float hpa, uint32_t now);
    void freeze() { ticking_ = false; }  // 下一次采样重新建立时钟基准。
    void reset() { *this = PressureRewards{}; }
    RewardFrame frame() const { return frame_; }

private:
    void advance(uint32_t delta);
    void check(float hpa, float threshold, bool& armed, Reward kind);

    RewardFrame frame_;
    Reward pending_[2] = {};
    uint32_t last_ms_ = 0;
    bool ticking_ = false;
    bool grown_ = false;  // 金币播放时临时显示小型，保留已经获得的成长。
    bool coin_armed_ = true;
    bool mushroom_armed_ = true;
};

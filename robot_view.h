#pragma once
#include <M5GFX.h>
#include "pressure_rewards.h"

// 只在实时图右边延伸一小段平台。历史图仍使用原始宽度和坐标。
namespace RobotView {
inline constexpr int Lane = 112;
inline constexpr int Headroom = 148;
inline constexpr uint32_t Gold = 0xFFCE46U;
inline constexpr uint32_t Violet = 0xD6A1FFU;

void badge(M5Canvas& cv, Reward kind, int x, int y);
void draw(M5Canvas& cv, int last_x, int last_y, RewardFrame frame);
}

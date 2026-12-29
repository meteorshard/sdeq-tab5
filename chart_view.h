#pragma once
#include <M5GFX.h>
#include "ui_layout.h"
#include "pressure_rewards.h"

namespace ChartView {
    void render(M5Canvas& cv, AppState state, int elapsed_ms, const ChartData& data,
                const ChartViewport& view, int selected_index = -1,
                Ui::Button pressed = Ui::Button::None, RewardFrame reward = {});
}

#pragma once
#include <M5Unified.h>
#include "chart_viewport.h"
#include "measurement.h"

namespace ChartView {
    void render(M5Canvas& cv, AppState state, int elapsed_ms, const ChartData& data,
                const ChartViewport& view, int selected_index = -1);
}

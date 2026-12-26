#pragma once
#include <Arduino.h>
#include <string>
#include <vector>

// 仅模拟触摸屏的原始输入。按下、移动、抬起状态由 M5Unified 的 Touch_Class 计算。
namespace m5gfx {
struct touch_point_t {
    int16_t x = -1, y = -1;
    uint16_t size = 0, id = 0;
};
struct LGFX_Device {
    std::vector<touch_point_t> points;
    size_t getTouchRaw(touch_point_t* out, size_t capacity) const {
        const size_t count = std::min(capacity, points.size());
        std::copy_n(points.begin(), count, out);
        return count;
    }
    void convertRawXY(touch_point_t*, size_t) {}
    void fillScreen(uint32_t) {}
    void setRotation(int) {}
};
}

namespace lgfx { constexpr int rgb565_nonswapped = 16; }

struct M5Canvas {
    struct Line { int x1, y1, x2, y2; uint32_t color; };
    struct Text { std::string value; int x, y; uint32_t color; };
    std::vector<Line> lines;
    std::vector<Text> texts;
    inline static M5Canvas* last_frame = nullptr;
    inline static std::vector<uint32_t> frame_times;
    int size = 1;
    uint32_t color = 0;

    explicit M5Canvas(m5gfx::LGFX_Device*) {}
    void fillScreen(uint32_t) {
        last_frame = this;
        frame_times.push_back(millis());
        lines.clear();
        texts.clear();
    }
    void setTextSize(int n) { size = n; }
    void setTextColor(uint32_t c, uint32_t) { color = c; }
    int textWidth(const char* text) const { return (int)strlen(text) * 6 * size; }
    void drawString(const char* text, int x, int y) { texts.push_back({text, x, y, color}); }
    void drawLine(int x1, int y1, int x2, int y2, uint32_t c) { lines.push_back({x1, y1, x2, y2, c}); }
    void setColorDepth(int) {}
    void setRotation(int) {}
    bool createSprite(int, int) { return true; }
    void pushSprite(int, int) {}
    void fillRoundRect(int, int, int, int, int, uint32_t) {}
    void drawRoundRect(int, int, int, int, int, uint32_t) {}
    void fillRect(int, int, int, int, uint32_t) {}
    void drawRect(int, int, int, int, uint32_t) {}
};

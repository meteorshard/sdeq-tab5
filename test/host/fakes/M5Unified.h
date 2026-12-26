#pragma once
#include <M5GFX.h>
#include <Touch_Class.hpp>

namespace m5 { using touch_detail_t = Touch_Class::touch_detail_t; }

inline struct FakeBoard {
    m5gfx::LGFX_Device Display;
    m5::Touch_Class Touch;
    int config() { return 0; }
    void begin(int) { Touch.begin(&Display); }
    void update() { Touch.update(millis()); }
} M5;

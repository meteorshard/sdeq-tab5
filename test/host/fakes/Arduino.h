#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

inline uint32_t simulated_ms = 0;
inline uint32_t millis() { return simulated_ms; }
inline void delay(uint32_t ms) { simulated_ms += ms; }
inline void vTaskDelay(uint32_t ms) { delay(ms); }
inline int pdMS_TO_TICKS(int ms) { return ms; }

// 主机只执行 loop 核心，记录绘制指令，不启动显示推送任务。
using SemaphoreHandle_t = int;
constexpr int portMAX_DELAY = 1;
constexpr int pdPASS = 1;
constexpr int pdTRUE = 1;
constexpr int pdFALSE = 0;
inline bool simulated_push_busy = false;
inline int simulated_submissions = 0;
inline int xSemaphoreCreateBinary() { return 1; }
inline int xSemaphoreTake(int, int timeout) {
    if (timeout != 0 || simulated_push_busy) return pdFALSE;
    ++simulated_submissions;
    return pdTRUE;
}
inline void xSemaphoreGive(int) {}
inline int xTaskCreatePinnedToCore(void (*)(void*), const char*, int, void*, int, void*, int) {
    return pdPASS;
}

inline struct FakeSerial {
    int messages = 0;
    void begin(int) {}
    void println(const char*) { ++messages; }
    void printf(const char* fmt, ...) {
        if (std::strncmp(fmt, "FPS", 3) != 0) ++messages;
    }
} Serial;

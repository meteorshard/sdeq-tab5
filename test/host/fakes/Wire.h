#pragma once
#include <Arduino.h>
#include <cassert>
#include <vector>

inline struct FakeWire {
    bool bus_ready = true;
    bool online = true;
    bool short_read = false;
    bool fail_next_trigger = false;
    int adc = 524288;  // 100 hPa
    std::vector<uint32_t> triggers;
    int reg = -1;
    int pos = 0;

    bool begin(int, int, int) { return bus_ready; }
    void beginTransmission(int addr) {
        assert(addr == 0x6D);
        reg = -1;
    }
    void write(int byte) {
        if (reg < 0) reg = byte;
        else assert(reg == 0x30 && byte == 0x0A);
    }
    int endTransmission(bool stop = true) {
        if (!stop) return 0;
        assert(reg == 0x30);
        triggers.push_back(millis());
        const bool ok = online && !fail_next_trigger;
        fail_next_trigger = false;
        return ok ? 0 : 2;
    }
    int requestFrom(int addr, int bytes) {
        assert(reg == 0x06 && addr == 0x6D && bytes == 3);
        pos = 0;
        return !online ? 0 : (short_read ? 2 : 3);
    }
    int read() {
        assert(pos < 3);
        return (adc >> (8 * (2 - pos++))) & 255;
    }
} Wire;

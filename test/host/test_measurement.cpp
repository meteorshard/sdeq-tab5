#include <cassert>
#include <Wire.h>
#include "measurement.h"
#include "sensor.h"

namespace {

// 每毫秒轮询一次真实采样状态机，I2C 及时间由测试控制。
struct Fixture {
    Measurement m;
    Fixture() {
        Wire = FakeWire{};
        Serial.messages = 0;
        m.begin();
    }

    void run(uint32_t duration) {
        for (uint32_t i = 0; i < duration; ++i) {
            m.update();
            ++simulated_ms;
        }
    }

    void record() {
        m.startCalibration();
        run(CALIB_DURATION_MS + SENSOR_CONV_MS);
        assert(m.state() == STATE_RUNNING && m.data().last() == 0);
        Wire.adc = 655360;  // 125 hPa
        run(SENSOR_CONV_MS);
        assert(m.data().last() == 25);
        for (size_t i = 1; i < Wire.triggers.size(); ++i) {
            assert(Wire.triggers[i] - Wire.triggers[i - 1] >= SENSOR_CONV_MS);
        }
    }
};

void checkCalibration() {
    for (int samples : {1, 46, 47, 48, 93}) {
        Fixture f;
        f.m.startCalibration();
        const uint32_t start = millis();
        for (int i = 0; i <= samples; ++i) {
            simulated_ms = start + i * CALIB_DURATION_MS / samples;
            f.m.update();
        }
        assert(f.m.state() == (samples < 47 ? STATE_CALIBRATION_FAILED : STATE_RUNNING));
    }

    Fixture f;
    f.m.startCalibration();
    f.run(1600);
    Wire.online = false;
    f.run(1000);
    Wire.online = true;
    Wire.adc = 1048576;
    f.run(405);
    assert(f.m.state() == STATE_CALIBRATION_FAILED);

    f.m.startCalibration();
    f.run(2850);
    Wire.online = false;
    f.run(170);
    assert(f.m.state() == STATE_CALIBRATION_FAILED);
}

void checkFailedStart() {
    for (int error = 0; error < 3; ++error) {
        Fixture f;
        if (error == 0) {
            Wire.bus_ready = false;
            f.m.begin();
        } else if (error == 1) Wire.online = false;
        else Wire.short_read = true;
        f.m.startCalibration();
        f.run(3010);
        assert(f.m.state() == STATE_CALIBRATION_FAILED && f.m.data().count() == 0);
        assert(!PressureSensor::isConverting() && Serial.messages == 1);
        assert(Wire.triggers.size() <= 13);
        Wire.bus_ready = Wire.online = true;
        Wire.short_read = false;
        f.run(750);
        assert(f.m.state() == STATE_CALIBRATION_FAILED);
        f.record();
    }
}

void checkPause(bool fail_last) {
    Fixture f;
    f.record();
    const int n = f.m.data().count();
    const size_t starts = Wire.triggers.size();
    Wire.short_read = fail_last;
    const auto before = millis();
    f.m.requestPause();
    assert(f.m.state() == STATE_PAUSING && millis() == before);
    assert(!f.m.update() && millis() == before);  // 等待转换期间不可阻塞
    f.run(3000);
    assert(f.m.state() == STATE_PAUSED && Wire.triggers.size() == starts);
    assert(f.m.data().count() == n + (fail_last ? 0 : 1));
    Wire.short_read = false;
    f.m.resume();
    f.run(100);
    assert(f.m.state() == STATE_RUNNING && f.m.data().last() == 25 && f.m.data().count() > n + 1);
}

void checkTransient(bool trigger) {
    Fixture f;
    f.record();
    if (trigger) Wire.fail_next_trigger = true;
    else Wire.short_read = true;
    f.run(40);
    const int n = f.m.data().count();
    Wire.short_read = false;
    f.run(350);
    assert(f.m.state() == STATE_RUNNING && f.m.data().count() > n && Serial.messages == 0);
}

void checkDisconnect(bool nack) {
    Fixture f;
    f.record();
    const auto& data = f.m.data();
    const int n = data.count();
    const size_t first = Wire.triggers.size();
    const uint32_t last_sample = Wire.triggers.back();
    Wire.online = !nack;
    Wire.short_read = !nack;
    f.run(SENSOR_TIMEOUT_MS - (millis() - last_sample));
    assert(f.m.state() == STATE_RUNNING);
    f.run(1);
    assert(f.m.state() == STATE_SENSOR_OFFLINE);
    f.run(1500);
    assert(Serial.messages == 1 && Wire.triggers.size() - first <= 8);
    for (size_t i = first + 1; i < Wire.triggers.size(); ++i) {
        assert(Wire.triggers[i] - Wire.triggers[i - 1] >= SENSOR_RETRY_MS);
    }

    Wire.online = true;
    Wire.short_read = true;
    f.run(600);
    assert(f.m.state() == STATE_SENSOR_OFFLINE);
    Wire.short_read = false;
    Wire.adc = 1048576;  // 200 hPa
    f.run(600);
    assert(f.m.state() == STATE_SENSOR_RECOVERED && Serial.messages == 2);
    assert(data.count() == n && data.last() == 25);

    Wire.online = false;
    f.run(600);
    assert(f.m.state() == STATE_SENSOR_OFFLINE);
    Wire.online = true;
    f.run(320);
    assert(f.m.state() == STATE_SENSOR_RECOVERED);
    for (int i = 0; i < SENSOR_RETRY_MS && !PressureSensor::isConverting(); ++i) f.run(1);
    assert(PressureSensor::isConverting());
    const size_t probe = Wire.triggers.size() - 1;
    f.m.startCalibration();
    Wire.short_read = true;
    f.run(3010);
    assert(Wire.triggers.size() > probe + 1);
    assert(Wire.triggers[probe + 1] - Wire.triggers[probe] >= SENSOR_CONV_MS);
    assert(f.m.state() == STATE_CALIBRATION_FAILED && data.count() == n && data.last() == 25);

    Wire.short_read = false;
    f.m.startCalibration();
    f.run(3001);
    assert(f.m.state() == STATE_RUNNING && data.count() == 0);
    f.run(100);
    assert(data.last() == 0);
}

} // namespace

void testMeasurement() {
    checkCalibration();
    checkFailedStart();
    checkPause(false);
    checkPause(true);
    checkTransient(false);
    checkTransient(true);
    checkDisconnect(true);
    checkDisconnect(false);
    simulated_ms = UINT32_MAX - 1555;
    checkPause(false);
    simulated_ms = UINT32_MAX - 3400;
    checkDisconnect(true);
    puts("通过 校准边界、非阻塞暂停、通信故障、限速重连、保留旧记录和计时器回绕");
}

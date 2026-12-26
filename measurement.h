#pragma once
#include <stdint.h>
#include "chart_data.h"

enum AppState {
    STATE_IDLE, STATE_CALIBRATING, STATE_RUNNING, STATE_PAUSING, STATE_PAUSED,
    STATE_CALIBRATION_FAILED, STATE_SENSOR_OFFLINE, STATE_SENSOR_RECOVERED,
};

class Measurement {
public:
    void begin();
    void startCalibration();
    void requestPause();
    void resume();
    bool update();  // 仅在追加了一个记录样本时返回 true

    AppState state() const { return state_; }
    const ChartData& data() const { return data_; }
    uint32_t calibrationElapsed(uint32_t now) const { return now - calib_start_ms_; }

private:
    void startSampling();
    bool sensorTimedOut() const;
    bool pollSensor(float& raw, bool probe_only);
    void updateCalibration();
    void failCalibration();
    void sensorOffline();
    void updateConnection();

    AppState state_ = STATE_IDLE;
    ChartData data_;
    float offset_ = 0.0f;
    double calib_sum_ = 0.0;
    int calib_count_ = 0;
    uint32_t calib_start_ms_ = 0;
    uint32_t last_sample_ms_ = 0;
    uint32_t last_trigger_ms_ = 0;
    bool retrying_ = false;
};

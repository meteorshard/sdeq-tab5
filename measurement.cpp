#include "measurement.h"
#include "sensor.h"
#include <math.h>

void Measurement::begin() {
    PressureSensor::begin();
    last_trigger_ms_ = millis() - SENSOR_CONV_MS;
}

void Measurement::startSampling() {
    PressureSensor::cancel();
    retrying_ = false;
    last_sample_ms_ = millis();  // 从开始采样计时，暂停时间不计入超时。
}

bool Measurement::sensorTimedOut() const {
    return millis() - last_sample_ms_ >= SENSOR_TIMEOUT_MS;
}

// 正常采样读完即触发下一次转换。触发失败、读失败和重连探测共用限速。
bool Measurement::pollSensor(float& raw, bool probe_only) {
    const bool ready = PressureSensor::readResultIfReady(&raw);
    const bool valid = ready && isfinite(raw);
    if (ready) {
        retrying_ = !valid;
        if (valid) last_sample_ms_ = millis();
    }

    // cancel() 仅丢弃结果，硬件仍可能在转换。重连后立即点校准也要等满一个周期。
    const uint32_t interval = (retrying_ || probe_only) ? SENSOR_RETRY_MS : SENSOR_CONV_MS;
    if (!PressureSensor::isConverting() && millis() - last_trigger_ms_ >= interval) {
        if (!PressureSensor::startConversion()) retrying_ = true;
        last_trigger_ms_ = millis();
    }
    return valid;
}

void Measurement::startCalibration() {
    if (state_ != STATE_IDLE && state_ != STATE_CALIBRATION_FAILED &&
        state_ != STATE_SENSOR_RECOVERED) return;
    state_ = STATE_CALIBRATING;
    calib_sum_ = 0.0;
    calib_count_ = 0;
    calib_start_ms_ = millis();
    startSampling();
}

void Measurement::failCalibration() {
    PressureSensor::cancel();
    state_ = STATE_CALIBRATION_FAILED;
    Serial.printf("Calibration failed (%d valid samples)\n", calib_count_);
}

void Measurement::updateCalibration() {
    // 断线前后的样本不能混入同一次归零。
    if (calib_count_ > 0 && sensorTimedOut()) {
        failCalibration();
        return;
    }

    float raw = NAN;
    if (pollSensor(raw, false)) {
        calib_sum_ += raw;
        ++calib_count_;
    }
    if (calibrationElapsed(millis()) < CALIB_DURATION_MS) return;
    if (calib_count_ < CALIB_MIN_SAMPLES || retrying_) {
        failCalibration();
        return;
    }

    // 成功后再清空旧记录。沿用正在进行的转换，避免重复触发。
    data_.reset();
    offset_ = (float)(calib_sum_ / calib_count_);
    state_ = STATE_RUNNING;
}

void Measurement::requestPause() {
    if (state_ != STATE_RUNNING) return;
    state_ = PressureSensor::isConverting() ? STATE_PAUSING : STATE_PAUSED;
}

void Measurement::resume() {
    if (state_ != STATE_PAUSED) return;
    startSampling();
    state_ = STATE_RUNNING;
}

void Measurement::sensorOffline() {
    state_ = STATE_SENSOR_OFFLINE;
    Serial.println("Sensor offline");
}

void Measurement::updateConnection() {
    // 探测读数不写入旧记录，等用户确认重新归零后再开始新记录。
    float raw = NAN;
    if (pollSensor(raw, true)) {
        if (state_ == STATE_SENSOR_OFFLINE) {
            state_ = STATE_SENSOR_RECOVERED;
            Serial.println("Sensor recovered. Recalibration required");
        }
    } else if (state_ == STATE_SENSOR_RECOVERED && sensorTimedOut()) {
        sensorOffline();
    }
}

bool Measurement::update() {
    float raw = NAN;
    switch (state_) {
        case STATE_CALIBRATING:
            updateCalibration();
            return false;
        case STATE_RUNNING:
            if (sensorTimedOut()) {
                sensorOffline();
                return false;
            }
            if (!pollSensor(raw, false)) return false;
            break;
        case STATE_PAUSING:
            // 主循环继续处理触摸，只收尾已触发的转换，不启动下一次。
            if (!PressureSensor::readResultIfReady(&raw)) return false;
            state_ = STATE_PAUSED;
            if (!isfinite(raw)) return false;
            break;
        case STATE_SENSOR_OFFLINE:
        case STATE_SENSOR_RECOVERED:
            updateConnection();
            return false;
        case STATE_IDLE:
        case STATE_PAUSED:
        case STATE_CALIBRATION_FAILED:
            return false;
    }

    data_.append(raw - offset_);
    return true;
}

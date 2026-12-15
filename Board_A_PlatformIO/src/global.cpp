/*
 * DỮ LIỆU DÙNG CHUNG GIỮA TASK ĐO, MQTT VÀ ESP-NOW
 * Thay vì chia sẻ từng biến nhiệt độ/độ ẩm rời, chia sẻ cả SensorSample bằng mutex.
 * Nhờ vậy nhiệt độ, cờ hợp lệ và seq của một snapshot luôn thuộc cùng lượt đo.
 */
#include "global.h"
#include "board_config.h"
#include <cmath>

SemaphoreHandle_t sampleMutex = nullptr;

namespace {
SensorSample sharedSample{NAN, NAN, 0, 0, SampleSource::Dht20, false, false};
}

// Task đo ghi cả mẫu trong một lần giữ khóa, rồi nhả ngay; không giữ khóa khi chờ I2C/mạng.
void storeSample(const SensorSample& sample) {
    xSemaphoreTake(sampleMutex, portMAX_DELAY);
    sharedSample = sample;
    xSemaphoreGive(sampleMutex);
}

// Trả bản sao để task MQTT/ESP-NOW dùng sau khi đã nhả mutex.
SensorSample latestSample() {
    xSemaphoreTake(sampleMutex, portMAX_DELAY);
    const SensorSample result = sharedSample;
    xSemaphoreGive(sampleMutex);
    return result;
}

// Mẫu chưa có seq hoặc quá 15 giây không được phát lại sau khi mạng hồi phục.
// Phép trừ uint32 vẫn hoạt động khi millis quay vòng.
bool sampleIsFresh(const SensorSample& sample, uint32_t nowMs) {
    return sample.sequence != 0 &&
           static_cast<uint32_t>(nowMs - sample.capturedAtMs) <=
               board_config::MaxSampleAgeMs;
}

// Tên nguồn thống nhất trên Serial và CoreIOT: dht20, modbus, test.
const char* sourceName(SampleSource source) {
    switch (source) {
        case SampleSource::Dht20: return "dht20";
        case SampleSource::Modbus: return "modbus";
        case SampleSource::Test: return "test";
    }
    return "unknown";
}

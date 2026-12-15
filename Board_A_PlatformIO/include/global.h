/*
 * SensorSample là một lượt đo đầy đủ, thay cho các biến float dùng chung rời rạc.
 * capturedAtMs là millis của A, không phải timestamp UTC.
 * valid chỉ nói nhiệt độ; humidityValid nói riêng độ ẩm. seq tăng cả khi đọc lỗi.
 * Trước khi dùng các hàm, main.cpp phải tạo sampleMutex thành công.
 */
#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <cstdint>

enum class SampleSource : uint8_t { Dht20 = 1, Modbus = 2, Test = 3 };

struct SensorSample {
    float temperature;       // °C; khi lỗi có thể là NaN, phải xem valid.
    float humidity;          // %RH, chỉ dùng khi humidityValid.
    uint32_t sequence;       // Bắt đầu 1 sau boot; 0 nghĩa chưa có mẫu.
    uint32_t capturedAtMs;   // Thời điểm hoàn thành lượt đọc trên A.
    SampleSource source;
    bool valid;
    bool humidityValid;
};

extern SemaphoreHandle_t sampleMutex;

void storeSample(const SensorSample& sample);
SensorSample latestSample();
bool sampleIsFresh(const SensorSample& sample, uint32_t nowMs);
const char* sourceName(SampleSource source);

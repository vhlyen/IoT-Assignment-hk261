// N06: callback nhanh ở task điều khiển, task riêng lưu flash và API đọc nhật ký.
#pragma once
#include <ArduinoJson.h>
#include "event_detector.h"
#include "event_journal.h"

namespace event_log {
struct Status {
    bool filesystemReady = false;
    bool saved = false;
    bool recoveryWarning = false;
    uint32_t pending = 0, dropped = 0, bootId = 0, count = 0;
};
bool begin();
// Chỉ gọi khi đang giữ policyMutex, để Detector không bị gọi đồng thời.
void observe(const fan_policy::State& state, uint32_t now);
void task(void*);
bool highTemperature();
// Trả các dòng từ mới nhất đến cũ nhất. Người gọi tự cấp tối đa Capacity dòng.
size_t snapshot(Record* out, size_t capacity, Status& status);
void writeRecordJson(JsonObject json, const Record& record);
}  // namespace event_log

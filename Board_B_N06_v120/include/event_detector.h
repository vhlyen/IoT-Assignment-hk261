/*
 * N06 — PHÁT HIỆN SỰ KIỆN, KHÔNG PHỤ THUỘC WEB HAY FLASH
 * Hàm observe được gọi khi đang giữ mutex của Policy. Mỗi lần đổi trạng thái
 * chỉ phát một sự kiện; 100 mẫu nóng liên tiếp không tạo 100 cảnh báo.
 * Ngưỡng riêng của nhật ký: >=32°C bắt đầu nóng, <=30°C kết thúc nóng.
 * Điều kiện này chạy cả trong Manual; không tự điều khiển GPIO.
 */
#pragma once
#include "fan_policy.h"

namespace event_log {
enum class Type : uint8_t {
    Boot, DataReady, DataLost, DataRestored, SensorInvalid, SensorRecovered,
    TemperatureHigh, TemperatureNormal, ModeChanged, FanOn, FanOff, SourceChanged
};
inline const char* typeName(Type type) {
    switch (type) {
        case Type::Boot: return "BOOT";
        case Type::DataReady: return "DATA_READY";
        case Type::DataLost: return "DATA_LOST";
        case Type::DataRestored: return "DATA_RESTORED";
        case Type::SensorInvalid: return "SENSOR_INVALID";
        case Type::SensorRecovered: return "SENSOR_RECOVERED";
        case Type::TemperatureHigh: return "TEMPERATURE_HIGH";
        case Type::TemperatureNormal: return "TEMPERATURE_NORMAL";
        case Type::ModeChanged: return "MODE_CHANGED";
        case Type::FanOn: return "FAN_ON";
        case Type::FanOff: return "FAN_OFF";
        case Type::SourceChanged: return "SOURCE_CHANGED";
    }
    return "UNKNOWN";
}
class Detector {
public:
    enum class Link : uint8_t { Waiting, Fresh, Invalid, Stale };
    Detector(uint32_t timeout, int32_t high, int32_t normal)
        : timeout_(timeout), high_(high), normal_(normal) {}
    bool hot() const { return hot_; }

    // emit chỉ chép sự kiện vào queue, không ghi flash hoặc gọi MQTT.
    template <typename Emit>
    void observe(const fan_policy::State& s, uint32_t now, Emit emit) {
        if (!initialized_) {
            initialized_ = true;
            previousMode_ = s.mode;
            previousFan_ = s.fanOn;
            emit(Type::Boot);
        }
        const bool fresh = s.hasSample && uint32_t(now - s.receivedAtMs) < timeout_;
        const Link next = fresh ? (s.sampleValid ? Link::Fresh : Link::Invalid)
                                : ((s.hasSample || now >= timeout_) ? Link::Stale : Link::Waiting);
        if (next != link_) {
            if (next == Link::Stale) emit(Type::DataLost);
            if (fresh && link_ == Link::Waiting) emit(Type::DataReady);
            if (fresh && link_ == Link::Stale) emit(Type::DataRestored);
            if (next == Link::Invalid) emit(Type::SensorInvalid);
            if (next == Link::Fresh && link_ == Link::Invalid) emit(Type::SensorRecovered);
            link_ = next;
        }
        if (s.hasSample && (!sourceKnown_ || s.simulated != previousSimulated_)) {
            if (sourceKnown_) emit(Type::SourceChanged);
            sourceKnown_ = true;
            previousSimulated_ = s.simulated;
        }
        // Mẫu cũ/không hợp lệ không được dùng để tạo hoặc kết thúc cảnh báo nóng.
        if (next == Link::Fresh) {
            if (!hot_ && s.temperatureCentiC >= high_) {
                hot_ = true;
                emit(Type::TemperatureHigh);
            } else if (hot_ && s.temperatureCentiC <= normal_) {
                hot_ = false;
                emit(Type::TemperatureNormal);
            }
        }
        if (s.mode != previousMode_) {
            previousMode_ = s.mode;
            emit(Type::ModeChanged);
        }
        if (s.fanOn != previousFan_) {
            previousFan_ = s.fanOn;
            emit(s.fanOn ? Type::FanOn : Type::FanOff);
        }
    }
private:
    uint32_t timeout_;
    int32_t high_, normal_;
    Link link_ = Link::Waiting;
    fan_policy::Mode previousMode_ = fan_policy::Mode::Manual;
    bool initialized_ = false, previousFan_ = false, hot_ = false;
    bool sourceKnown_ = false, previousSimulated_ = false;
};
}  // namespace event_log

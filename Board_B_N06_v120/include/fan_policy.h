/*
 * QUY TẮC QUẠT — PHẦN THUẦN, KHÔNG PHỤ THUỘC ARDUINO
 * State là trạng thái; Policy nhận sự kiện rồi quyết định ON/OFF.
 * File này không biết MQTT/web/GPIO, vì vậy có thể kiểm tra bằng g++ mà chưa có kit.
 */
#pragma once
#include "espnow_protocol.h"
#include <cstdint>

namespace fan_policy {
enum class Mode : uint8_t { Manual, Auto };
enum class Reason : uint8_t {
    Boot, Manual, AutoHigh, AutoLow, AutoHold, MissingSample,
    InvalidSample, StaleSample, OutputNotConfigured, Updating
};
enum class Error : uint8_t { None, AutoMode, Updating, OutputNotConfigured };
struct State {
    Mode mode = Mode::Manual;
    Reason reason = Reason::Boot;
    bool fanOn = false;
    bool outputConfigured = false;
    bool updating = false;
    bool hasSample = false;     // Đã nhận được lượt đo; lượt đó có thể báo lỗi.
    bool sampleValid = false;   // Nhiệt độ của lượt gần nhất có hợp lệ không.
    bool simulated = false;
    uint32_t bootId = 0;         // Phân biệt các lần A khởi động/reset.
    uint32_t sequence = 0;       // Chỉ so thứ tự trong cùng một bootId.
    uint32_t receivedAtMs = 0;   // Đồng hồ B tại lúc nhận, dùng cho timeout.
    int32_t temperatureCentiC = board_link::MissingValue;
    uint32_t revision = 1;  // Số lần trạng thái thay đổi, không phải seq radio.
};
class Policy {
public:
    // timeout tính theo thời gian B nhận. Ngưỡng centi-°C: 3200/3000.
    Policy(uint32_t timeoutMs, int32_t onCentiC, int32_t offCentiC,
           bool outputConfigured)
        : timeoutMs_(timeoutMs), on_(onCentiC), off_(offCentiC) {
        state_.outputConfigured = outputConfigured;
    }
    // Chỉ dùng trực tiếp khi đã được lớp fan_control bảo vệ bằng mutex.
    const State& state() const { return state_; }
    // Trừ uint32 xử lý cả lúc millis quay vòng; có mẫu != mẫu hợp lệ.
    bool fresh(uint32_t now) const {
        return state_.hasSample &&
               static_cast<uint32_t>(now - state_.receivedAtMs) < timeoutMs_;
    }
    // Lệnh tay: bị chặn khi OTA hoặc Auto; không báo ON nếu GPIO chưa hợp lệ.
    Error setFan(bool on, uint32_t now) {
        tick(now);
        if (state_.updating) return Error::Updating;
        if (state_.mode == Mode::Auto) return Error::AutoMode;
        if (on && !state_.outputConfigured) return Error::OutputNotConfigured;
        changeOutput(on, Reason::Manual);
        return Error::None;
    }
    // Chỉ chuyển thật sự về Manual mới ép OFF. Lặp lại cùng mode là idempotent.
    Error setMode(Mode mode, uint32_t now) {
        if (state_.updating) return Error::Updating;
        if (state_.mode != mode) {
            state_.mode = mode;
            ++state_.revision;
            if (mode == Mode::Manual) changeOutput(false, Reason::Manual);
        }
        tick(now);
        return Error::None;
    }
    // Gói đợi trong queue quá lâu cũng bị bỏ. Seq trùng/cũ không gia hạn timeout.
    bool accept(const board_link::SensorPacket& packet, uint32_t receivedAt,
                uint32_t now) {
        if (static_cast<uint32_t>(now - receivedAt) >= timeoutMs_) return false;
        if (state_.hasSample) {
            if (packet.bootId == state_.bootId) {
                if (static_cast<int32_t>(packet.sequence - state_.sequence) <= 0)
                    return false;
            } else {
                // bootId đổi cho biết A reset. Nhớ các boot cũ để tránh gói trễ đảo lại phiên.
                for (uint8_t i = 0; i < retiredCount_; ++i)
                    if (retiredBoots_[i] == packet.bootId) return false;
                retiredBoots_[retiredNext_] = state_.bootId;
                retiredNext_ = (retiredNext_ + 1) % 4;
                if (retiredCount_ < 4) ++retiredCount_;
            }
        }
        state_.hasSample = true;
        state_.sampleValid = (packet.flags & board_link::TemperatureValid) != 0;
        state_.simulated = (packet.flags & board_link::Simulated) != 0;
        state_.temperatureCentiC = state_.sampleValid
                                      ? packet.temperatureCentiC
                                      : board_link::MissingValue;
        state_.bootId = packet.bootId;
        state_.sequence = packet.sequence;
        state_.receivedAtMs = receivedAt;
        ++state_.revision;
        tick(now);
        return true;
    }
    // Mỗi phiên OTA chuyển Manual/OFF và khóa mọi lệnh thay đổi từ web/RPC.
    void beginUpdate() {
        state_.updating = true;
        state_.mode = Mode::Manual;
        ++state_.revision;
        changeOutput(false, Reason::Updating);
    }
    // Khi tải lỗi, firmware cũ tiếp tục chạy ở Manual/OFF.
    void endFailedUpdate() {
        state_.updating = false;
        ++state_.revision;
        changeOutput(false, Reason::Manual);
    }
    // Được task gọi khoảng 20 ms/lần, không phụ thuộc server có kết nối hay không.
    void tick(uint32_t now) {
        if (state_.updating) {
            changeOutput(false, Reason::Updating);
            return;
        }
        // Manual không dùng nhiệt độ để ghi đè trạng thái người dùng đã chọn.
        if (state_.mode == Mode::Manual) return;
        if (!state_.hasSample) {
            changeOutput(false, Reason::MissingSample);
        } else if (!fresh(now)) {
            changeOutput(false, Reason::StaleSample);
        } else if (!state_.sampleValid) {
            changeOutput(false, Reason::InvalidSample);
        } else if (!state_.outputConfigured) {
            changeOutput(false, Reason::OutputNotConfigured);
        // Hysteresis: >=32 ON, <=30 OFF, giữa hai ngưỡng giữ trạng thái trước.
        } else if (state_.temperatureCentiC >= on_) {
            changeOutput(true, Reason::AutoHigh);
        } else if (state_.temperatureCentiC <= off_) {
            changeOutput(false, Reason::AutoLow);
        } else {
            changeOutput(state_.fanOn, Reason::AutoHold);
        }
    }
private:
    // revision tăng khi trạng thái/ý nghĩa thay đổi, giúp MQTT biết cần gửi snapshot mới.
    void changeOutput(bool on, Reason reason) {
        if (state_.fanOn != on || state_.reason != reason) {
            state_.fanOn = on;
            state_.reason = reason;
            ++state_.revision;
        }
    }
    State state_{};
    uint32_t timeoutMs_;
    int32_t on_;
    int32_t off_;
    uint32_t retiredBoots_[4]{};
    uint8_t retiredCount_ = 0;
    uint8_t retiredNext_ = 0;
};
// Chuỗi JSON thống nhất giữa web, RPC và telemetry: không tự đổi sang chữ hoa.
inline const char* modeName(Mode mode) {
    return mode == Mode::Manual ? "manual" : "auto";
}
// Mã lý do ngắn để chẩn đoán qua Serial/CoreIOT.
inline const char* reasonName(Reason reason) {
    switch (reason) {
        case Reason::Boot: return "boot";
        case Reason::Manual: return "manual";
        case Reason::AutoHigh: return "auto_high";
        case Reason::AutoLow: return "auto_low";
        case Reason::AutoHold: return "auto_hold";
        case Reason::MissingSample: return "missing_sample";
        case Reason::InvalidSample: return "invalid_sample";
        case Reason::StaleSample: return "stale_sample";
        case Reason::OutputNotConfigured: return "output_not_configured";
        case Reason::Updating: return "updating";
    }
    return "unknown";
}
// Mã lỗi để HTTP/RPC thông báo từ chối mà không thực hiện sai lệnh.
inline const char* errorName(Error error) {
    switch (error) {
        case Error::None: return "";
        case Error::AutoMode: return "auto_mode";
        case Error::Updating: return "updating";
        case Error::OutputNotConfigured: return "output_not_configured";
    }
    return "unknown";
}
}  // namespace fan_policy

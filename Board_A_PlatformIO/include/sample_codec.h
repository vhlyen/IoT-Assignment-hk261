/*
 * CHUYỂN ĐỔI GIÁ TRỊ MODBUS — HÀM THUẦN CÓ TEST NATIVE
 * ModbusMaster đã ghép byte thành uint16 đúng thứ tự trong mỗi register.
 * Float32 vẫn cần chọn thứ tự HAI WORD theo đúng datasheet.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>

namespace sample_codec {
// Gia tri uint16 tren duong truyen duoc ModbusMaster tra ve dung thu tu byte.
enum class RegisterType { Signed16, Unsigned16, Float32HighFirst, Float32LowFirst };

// Giải mã raw trước, sau đó temperature = raw * scale + offset.
// Số signed16 âm được đổi rõ ràng theo two-complement; float dùng memcpy tránh alias sai.
inline float decodeRegisters(const uint16_t* words, RegisterType type,
                             float scale, float offset) {
    float raw = 0;
    if (type == RegisterType::Signed16) {
        const int32_t signedRaw = words[0] < 0x8000
                                     ? words[0]
                                     : static_cast<int32_t>(words[0]) - 65536;
        raw = static_cast<float>(signedRaw);
    } else if (type == RegisterType::Unsigned16) {
        raw = static_cast<float>(words[0]);
    } else {
        const bool highFirst = type == RegisterType::Float32HighFirst;
        const uint32_t bits = (static_cast<uint32_t>(words[highFirst ? 0 : 1]) << 16) |
                              words[highFirst ? 1 : 0];
        static_assert(sizeof(float) == sizeof(bits), "Float32 is required.");
        std::memcpy(&raw, &bits, sizeof(raw));
    }
    return raw * scale + offset;
}

// Từ chối NaN/vô cực và số ngoài khoảng hỗ trợ; đây không phải kiểm chuẩn độ chính xác cảm biến.
inline bool temperatureValid(float value) {
    return std::isfinite(value) && value >= -50.0f && value <= 150.0f;
}
}  // namespace sample_codec

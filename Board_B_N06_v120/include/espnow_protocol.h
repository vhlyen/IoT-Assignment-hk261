/*
 * HỢP ĐỒNG RADIO A/B — HAI BOARD PHẢI DÙNG CÙNG FILE
 * Định dạng cố định 24 byte, little-endian trên ESP32; số đo dùng đơn vị 1/100.
 * Thay struct/version ở một board thì phải cập nhật board kia và kiểm thử lại.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <limits>

// Copy file nay sang Board B de dung cung dinh dang du lieu.
// ESP32 A/B dung little-endian. Packet nay co version va do dai co dinh.
namespace board_link {
constexpr uint16_t Magic = 0x4142;
constexpr uint8_t Version = 1;
constexpr uint8_t TemperatureValid = 1;
constexpr uint8_t HumidityValid = 2;
constexpr uint8_t Simulated = 4;
constexpr int32_t MissingValue = std::numeric_limits<int32_t>::min();

struct __attribute__((packed)) SensorPacket {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint32_t bootId;
    uint32_t sequence;
    uint32_t capturedAtMs;
    int32_t temperatureCentiC;
    int32_t humidityCentiPercent;
};
static_assert(sizeof(SensorPacket) == 24, "A and B require the same 24-byte format.");

// Copy byte vào struct trước khi đọc; kiểm tra length/magic/version/cờ và khoảng giá trị.
// Gói đúng định dạng vẫn có thể báo mẫu lỗi: cần xem TemperatureValid trước khi dùng số.
inline bool decode(const uint8_t* data, size_t length, SensorPacket& packet) {
    if (data == nullptr || length != sizeof(SensorPacket)) {
        return false;
    }
    std::memcpy(&packet, data, sizeof(packet));
    if (packet.magic != Magic || packet.version != Version || packet.sequence == 0 ||
        (packet.flags & ~uint8_t(TemperatureValid | HumidityValid | Simulated)) != 0) {
        return false;
    }
    if ((packet.flags & TemperatureValid) != 0 &&
        (packet.temperatureCentiC < -5000 || packet.temperatureCentiC > 15000)) {
        return false;
    }
    if ((packet.flags & HumidityValid) != 0 &&
        (packet.humidityCentiPercent < 0 || packet.humidityCentiPercent > 10000)) {
        return false;
    }
    return true;
}
}  // namespace board_link

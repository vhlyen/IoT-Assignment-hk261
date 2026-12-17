/*
 * N06 — ĐỊNH DẠNG LƯU 64 SỰ KIỆN GẦN NHẤT
 * Hai file luân phiên giữ bản cũ nếu mất nguồn giữa lúc ghi bản mới.
 * CRC32 phát hiện file bị ghi dở/hỏng; không phải chữ ký bảo mật.
 * File này thuần C++, dùng chung cho firmware và kiểm tra trên laptop.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace event_log {
constexpr size_t Capacity = 64;
constexpr uint32_t Magic = 0x4e30364a;
constexpr uint32_t FormatVersion = 1;
enum Flags : uint8_t { FanIsOn = 1, Simulated = 2, TemperatureValid = 4, HasSource = 8 };
struct Record {
    uint32_t id = 0, bootId = 0, uptimeMs = 0, epoch = 0;
    int32_t temperatureCentiC = 0;
    uint8_t type = 0, mode = 0, flags = 0, reason = 0;
};
static_assert(sizeof(Record) == 24, "Dinh dang N06 phai on dinh.");
struct Header {
    uint32_t magic = Magic, version = FormatVersion, generation = 0;
    uint32_t nextId = 1, count = 0, crc = 0;
};
struct Image { Header header{}; Record records[Capacity]{}; };
static_assert(sizeof(Image) == 1560, "Kich thuoc journal N06 khong dung.");

inline uint32_t checksum(const Image& image) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&image);
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < sizeof(Image); ++i) {
        // Bỏ chính trường CRC ra khỏi phép tính.
        if (i >= offsetof(Header, crc) && i < offsetof(Header, crc) + sizeof(uint32_t)) continue;
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}
inline bool valid(const Image& image) {
    if (image.header.magic != Magic || image.header.version != FormatVersion ||
        image.header.count > Capacity || image.header.nextId == 0 ||
        image.header.crc != checksum(image)) return false;
    uint32_t previous = 0;
    for (size_t i = 0; i < image.header.count; ++i) {
        if (image.records[i].id <= previous || image.records[i].id >= image.header.nextId ||
            image.records[i].type > 11 || image.records[i].mode > 1) return false;
        previous = image.records[i].id;
    }
    return true;
}
inline void append(Image& image, Record record) {
    if (image.header.count == Capacity) {
        std::memmove(image.records, image.records + 1, (Capacity - 1) * sizeof(Record));
        --image.header.count;
    }
    record.id = image.header.nextId++;
    image.records[image.header.count++] = record;
}
// So sánh generation vẫn đúng khi bộ đếm uint32_t quay vòng.
inline bool newer(uint32_t a, uint32_t b) { return int32_t(a - b) > 0; }
}  // namespace event_log

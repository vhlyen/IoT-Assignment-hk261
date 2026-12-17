/*
 * KIỂM TRA DỮ LIỆU TỪ MẠNG
 * Parser tự kiểm tra tràn uint32 và ký tự thừa, không dùng atoi trên chuỗi tùy ý.
 * Các hàm thuần được kiểm tra trong tools/check_logic.cpp.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace protocol_utils {
// Đọc một số thập phân không dấu, dời con trỏ tới ký tự tiếp theo; từ chối số tràn.
inline bool parseNumber(const char*& cursor, uint32_t& number) {
    if (*cursor < '0' || *cursor > '9') return false;
    number = 0;
    do {
        const uint32_t digit = static_cast<uint32_t>(*cursor - '0');
        if (number > (UINT32_MAX - digit) / 10) return false;
        number = number * 10 + digit;
        ++cursor;
    } while (*cursor >= '0' && *cursor <= '9');
    return true;
}
// Nhận đúng v2/fw/response/<id>/chunk/<index>, không nhận hậu tố lạ hoặc số âm.
inline bool chunkTopic(const char* topic, uint32_t& request, uint32_t& chunk) {
    const char* prefix = "v2/fw/response/";
    if (topic == nullptr || std::strncmp(topic, prefix, std::strlen(prefix)) != 0)
        return false;
    const char* cursor = topic + std::strlen(prefix);
    if (!parseNumber(cursor, request) || std::strncmp(cursor, "/chunk/", 7) != 0)
        return false;
    cursor += 7;
    return parseNumber(cursor, chunk) && *cursor == '\0';
}
// Lấy request ID để trả RPC đúng topic; tránh ghép lại một đường dẫn do bên gửi chèn vào.
inline bool rpcRequest(const char* topic, uint32_t& request) {
    const char* prefix = "v1/devices/me/rpc/request/";
    if (topic == nullptr || std::strncmp(topic, prefix, std::strlen(prefix)) != 0)
        return false;
    const char* cursor = topic + std::strlen(prefix);
    return parseNumber(cursor, request) && *cursor == '\0';
}
// Checksum SHA256 phải có đúng 64 ký tự hex, không phải chuỗi tên thuật toán.
inline bool sha256Hex(const char* value) {
    if (value == nullptr || std::strlen(value) != 64) return false;
    for (size_t i = 0; i < 64; ++i) {
        const char c = value[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}
// So 32 byte digest thực tế với chuỗi hex từ server; chấp nhận chữ hoa hoặc chữ thường.
inline bool checksumMatches(const uint8_t digest[32], const char* expected) {
    if (!sha256Hex(expected)) return false;
    const char* alphabet = "0123456789abcdef";
    for (size_t i = 0; i < 64; ++i) {
        char c = expected[i];
        if (c >= 'A' && c <= 'F') c += 'a' - 'A';
        const uint8_t value = (i & 1) ? digest[i / 2] & 15 : digest[i / 2] >> 4;
        if (alphabet[value] != c) return false;
    }
    return true;
}
}  // namespace protocol_utils

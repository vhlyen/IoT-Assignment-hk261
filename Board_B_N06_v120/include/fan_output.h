#pragma once
/*
 * ÁNH XẠ TRẠNG THÁI QUẠT SANG HAI MỨC LOGIC
 * Hàm thuần: không đụng GPIO, không cần kit, có thể kiểm tra bằng g++.
 * Khi OFF luôn trả LOW/LOW. Khi ON chỉ một trong hai chân được HIGH.
 * Các mức này dành cho module quạt hai đầu vào; không phải relay một chân.
 */
namespace fan_output {
struct Levels {
    bool s1;
    bool s2;
};
inline Levels dualInput(bool on, bool reverse) {
    if (!on) return {false, false};
    return reverse ? Levels{false, true} : Levels{true, false};
}
}  // namespace fan_output

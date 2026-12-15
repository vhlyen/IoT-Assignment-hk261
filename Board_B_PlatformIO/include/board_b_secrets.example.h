#pragma once
/*
 * BƯỚC NHẬP CẤU HÌNH CHO B
 * 1) Copy file này thành board_b_secrets.h trong cùng thư mục include.
 * 2) Điền Wi-Fi 2.4 GHz và token Device "Fan Control B".
 * 3) Nạp thử để lấy Station MAC ở log của A, rồi điền vào macro phía dưới.
 * Không điền token Room Sensor A vào B. Không cần mật khẩu tài khoản CoreIOT.
 */
constexpr const char* WIFI_NAME = "YOUR_WIFI_SSID";
constexpr const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
constexpr const char* COREIOT_TOKEN = "TOKEN_DEVICE_B";

// Ví dụ MAC AA:BB:CC:DD:EE:FF -> {0xAA,0xBB,0xCC,0xDD,0xEE,0xFF}.
// Thay ví dụ bằng MAC THẬT của board A. Toàn số 0 = chưa ghép.
#define BOARD_B_PEER_MAC {0, 0, 0, 0, 0, 0}

// Nếu cắm quạt ở D7–D8 thì giữ 10 và 17. Cổng khác phải tra pinout trước.
// Đây là chân tín hiệu, không phải chân cấp nguồn động cơ.
#ifndef BOARD_B_FAN_S1
#define BOARD_B_FAN_S1 10
#endif
#ifndef BOARD_B_FAN_S2
#define BOARD_B_FAN_S2 17
#endif

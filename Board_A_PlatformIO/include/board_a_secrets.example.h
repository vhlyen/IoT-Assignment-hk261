#pragma once
/*
 * Copy thành board_a_secrets.h trong cùng thư mục, rồi điền thông tin thật.
 * A chỉ dùng token Device Room Sensor A, không dùng token Fan Control B.
 * Macro MAC là Station MAC của BOARD B. Chưa có MAC thì giữ toàn 0,
 * nạp thử để xem log rồi điền sau. MQTT/cảm biến vẫn chạy khi chưa ghép.
 */
constexpr const char* WIFI_NAME = "YOUR_WIFI_SSID";
constexpr const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
constexpr const char* COREIOT_TOKEN = "TOKEN_DEVICE_A";
#define BOARD_A_PEER_MAC {0, 0, 0, 0, 0, 0}

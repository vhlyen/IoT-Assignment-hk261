#pragma once
/*
 * CẤU HÌNH BOARD B
 * - Sửa Wi-Fi/token/MAC trong board_b_secrets.h trên máy nạp.
 * - Mặc định dùng quạt mini OhStem tại cổng D7–D8: GPIO 10/17.
 * - Số GPIO là số chân ESP32-S3; chữ D7 in trên board KHÔNG có nghĩa GPIO 7.
 * - Bộ source ghim Arduino-ESP32 2.0.17 để API ESP-NOW/OTA không đổi giữa các máy.
 */
#include <Arduino.h>
#include <cstdint>

#if __has_include("board_b_secrets.h")
#include "board_b_secrets.h"
#else
// Chưa có file riêng vẫn build được, nhưng giá trị mẫu không đăng nhập được.
#include "board_b_secrets.example.h"
#endif

#ifndef BOARD_B_FIRMWARE_VERSION
#define BOARD_B_FIRMWARE_VERSION "1.0.0"
#endif
#ifndef BOARD_B_FAN_S1
#define BOARD_B_FAN_S1 10
#endif
#ifndef BOARD_B_FAN_S2
#define BOARD_B_FAN_S2 17
#endif
#ifndef BOARD_B_SINGLE_PIN_TEST
#define BOARD_B_SINGLE_PIN_TEST 0
#endif
#ifndef BOARD_B_FAN_SELF_TEST
#define BOARD_B_FAN_SELF_TEST 0
#endif
#ifndef BOARD_B_PEER_MAC
#define BOARD_B_PEER_MAC {0, 0, 0, 0, 0, 0}
#endif

namespace board_config {
// Title giữ cố định cho cả 1.0.0 và 1.1.0. Chỉ version đổi khi làm OTA.
constexpr const char* FirmwareTitle = "BTL_Fan_B";
constexpr const char* FirmwareVersion = BOARD_B_FIRMWARE_VERSION;
constexpr const char* MqttHost = "app.coreiot.io";
constexpr uint16_t MqttPort = 1883;
constexpr uint32_t MqttRetryMs = 5000;
constexpr uint32_t WifiRetryMs = 15000;
constexpr uint32_t TelemetryIntervalMs = 5000;

// Quạt có sẵn mạch điều khiển và hai tín hiệu S1/S2.
// ON thuận: S1=HIGH, S2=LOW. OFF: cả hai LOW. Không dùng HIGH/HIGH để bật.
// Nếu chiều gió chưa đúng, đổi FanReverse=true rồi nạp lại.
constexpr int FanS1 = BOARD_B_FAN_S1;
constexpr int FanS2 = BOARD_B_FAN_S2;
constexpr bool FanReverse = false;
// Chỉ environment yolo_uno_led_test dùng một chân cho LED NGOÀI qua điện trở.
constexpr bool SinglePinOutput = BOARD_B_SINGLE_PIN_TEST != 0;
constexpr bool SinglePinActiveHigh = true;

// Chỉ nhận gói có MAC nguồn trùng MAC Station của A.
// MAC = 0 nghĩa chưa ghép, Manual/web vẫn hoạt động.
constexpr bool EspNowEnabled = true;
constexpr uint8_t BoardAMac[6] = BOARD_B_PEER_MAC;
constexpr uint8_t OfflineWifiChannel = 1;
// Đơn vị centi-°C: 3200=32°C, 3000=30°C; không dùng float trong gói radio.
constexpr uint32_t SensorTimeoutMs = 15000;
constexpr int32_t AutoOnCentiC = 3200;
constexpr int32_t AutoOffCentiC = 3000;

constexpr uint16_t WebPort = 80;
// OTA do server gán package; không có route web upload tùy ý.
constexpr bool OtaEnabled = true;
constexpr uint16_t OtaChunkSize = 1024;
constexpr uint32_t OtaChunkTimeoutMs = 10000;
constexpr uint8_t OtaMaxChunkAttempts = 3;
constexpr uint32_t OtaMetadataPollMs = 60000;
constexpr uint32_t OtaRetryCooldownMs = 60000;
static_assert(AutoOffCentiC < AutoOnCentiC, "Nguong OFF phai nho hon nguong ON.");
}  // namespace board_config

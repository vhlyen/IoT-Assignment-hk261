/*
 * ĐIỂM BẮT ĐẦU BOARD B — CÙNG KIỂU SETUP/TASK NHƯ LAB
 * setup: OFF đầu ra -> Serial -> Wi-Fi -> ESP-NOW -> tạo các task điều khiển, RX, web, MQTT và nhật ký N06.
 * loop: nhường CPU; phần việc thực tế nằm trong task và không phụ thuộc loop.
 * Environment fan_test chỉ thử quạt tại bàn, không nối CoreIOT.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <cstring>
#include "board_config.h"
#include "fan_control.h"
#include "coreiot_client.h"
#include "espnow_receiver.h"
#include "web_server.h"
#include "event_log.h"

void setup() {
    Serial.begin(115200);
    if (!beginFanControl()) {
        Serial.println("[B][FATAL] Khong tao duoc bo dieu khien.");
        return;
    }
    delay(1500);  // Cho cổng USB Serial xuất hiện; quạt đã OFF trước khoảng chờ này.
    Serial.printf("\n[B] %s version=%s mode=manual fan=OFF\n",
                  board_config::FirmwareTitle, board_config::FirmwareVersion);
    Serial.printf("[B][CONFIG] S1=%d S2=%d singlePin=%d outputConfigured=%d\n",
                  board_config::FanS1, board_config::FanS2,
                  board_config::SinglePinOutput, fanOutputConfigured);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    esp_wifi_set_channel(board_config::OfflineWifiChannel, WIFI_SECOND_CHAN_NONE);
    Serial.printf("[B] Station MAC=%s\n", WiFi.macAddress().c_str());

#if BOARD_B_FAN_SELF_TEST
    // Test phần cứng riêng: OFF/ON ba lượt, mỗi mức 2 giây, cuối cùng luôn OFF.
    // Không tạo task mạng nên thiếu Wi-Fi/token/MAC vẫn thử được.
    Serial.println("[B][SELFTEST] Thu quat 3 luot. Ket thuc se giu OFF.");
    if (!fanOutputConfigured) {
        Serial.println("[B][SELFTEST] GPIO khong hop le, dung test.");
        return;
    }
    for (int turn = 0; turn < 3; ++turn) {
        commandFan(false);
        delay(2000);
        commandFan(true);
        delay(2000);
    }
    commandFan(false);
    Serial.println("[B][SELFTEST] DONE. Quat OFF. Nap yolo_uno de dung IoT.");
    return;
#endif

    event_log::begin();
    if (WIFI_NAME[0] != '\0' && std::strcmp(WIFI_NAME, "YOUR_WIFI_SSID") != 0)
        WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    else
        Serial.println("[B][CONFIG] Dien Wi-Fi trong include/board_b_secrets.h.");
    beginEspNowReceiver();
    // FreeRTOS cấp stack theo byte trên ESP32. Task điều khiển/RX ưu tiên 2,
    // cao hơn web/MQTT (1), để timeout vẫn được xử lý khi mạng đang chờ.
    if (xTaskCreate(fan_control_task, "Fan Control", 4096, nullptr, 2, nullptr) != pdPASS ||
        xTaskCreate(espnow_receiver_task, "ESP-NOW RX", 4096, nullptr, 2, nullptr) != pdPASS ||
        xTaskCreate(event_log::task, "N06 Journal", 8192, nullptr, 1, nullptr) != pdPASS ||
        xTaskCreate(web_server_task, "Local Web", 8192, nullptr, 1, nullptr) != pdPASS ||
        xTaskCreate(coreiot_task, "CoreIOT", 12288, nullptr, 1, nullptr) != pdPASS) {
        // Lỗi thiếu RAM tạo task: không tiếp tục điều khiển một hệ thống chạy thiếu phần.
        beginFirmwareUpdate();
        Serial.println("[B][FATAL] Khong tao duoc task; giu dau ra OFF, hay reset.");
    }
}
void loop() { delay(1000); }
